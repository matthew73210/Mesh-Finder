#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gnss.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/lora.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/printk.h>

#include "survey.h"
#include "discovery.h"
#include "ble_console.h"

static const struct device *const radio = DEVICE_DT_GET(DT_ALIAS(lora0));
static const struct device *const gps = DEVICE_DT_GET(DT_ALIAS(survey_gnss));
static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct device *const screen = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static const struct gpio_dt_spec backlight =
	GPIO_DT_SPEC_GET(DT_ALIAS(survey_backlight), gpios);

static struct lora_modem_config listen_config = {
	.frequency = 869618000,
	.bandwidth = BW_62_KHZ,
	.datarate = SF_8,
	.coding_rate = CR_4_5,
	.preamble_len = 32,
	.tx = false,
	.public_network = false,
	.packet_crc_disable = false,
};

K_MSGQ_DEFINE(console_packets, sizeof(struct observation), 32, 8);

struct advert_frame {
	uint32_t packet;
	uint16_t length;
	uint8_t bytes[MESHCORE_ADVERT_MAX_BYTES];
};

K_MSGQ_DEFINE(advert_frames, sizeof(struct advert_frame), 8, 4);

static struct k_spinlock status_lock;
static struct survey_state survey;
static struct discovery nodes;
static atomic_t console_drops;
static atomic_t advert_drops;
static atomic_t status_page;
static uint32_t rejected_adverts;

static void page_button(struct input_event *event, void *user_data)
{
	ARG_UNUSED(user_data);

	if (event->type == INPUT_EV_KEY && event->code == INPUT_KEY_0 && event->value == 1) {
		atomic_xor(&status_page, 1);
	}
}

INPUT_CALLBACK_DEFINE(DEVICE_DT_GET(DT_ALIAS(survey_buttons)), page_button, NULL);

static void receive_fix(const struct device *dev, const struct gnss_data *data)
{
	ARG_UNUSED(dev);

	const struct survey_fix fix = {
		.acquired_ms = k_uptime_get(),
		.latitude_ndeg = data->nav_data.latitude,
		.longitude_ndeg = data->nav_data.longitude,
		.utc_ms_of_day = (data->utc.hour * 60U + data->utc.minute) * 60000U
			+ data->utc.millisecond,
		.hdop_milli = data->info.hdop,
		.satellites = data->info.satellites_cnt,
		.quality = data->info.fix_quality,
		.valid = (data->info.fix_status == GNSS_FIX_STATUS_GNSS_FIX ||
			  data->info.fix_status == GNSS_FIX_STATUS_DGNSS_FIX) &&
			data->info.fix_quality != GNSS_FIX_QUALITY_INVALID &&
			data->info.fix_quality != GNSS_FIX_QUALITY_ESTIMATED,
	};

	k_spinlock_key_t key = k_spin_lock(&status_lock);

	survey_update_fix(&survey, &fix);
	k_spin_unlock(&status_lock, key);
}

GNSS_DT_DATA_CALLBACK_DEFINE(DT_ALIAS(survey_gnss), receive_fix);

static void receive_frame(const struct device *dev, uint8_t *data,
			  uint16_t size, int16_t rssi, int8_t snr,
			  void *user_data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);

	const int64_t received_ms = k_uptime_get();

	if (data == NULL || size == 0) {
		return;
	}

	k_spinlock_key_t key = k_spin_lock(&status_lock);
	const struct observation packet = survey_observe(&survey, received_ms, size, rssi, snr);

	k_spin_unlock(&status_lock, key);

	if (k_msgq_put(&console_packets, &packet, K_NO_WAIT) != 0) {
		atomic_inc(&console_drops);
	}

	if (meshcore_advert_candidate(data, size)) {
		struct advert_frame frame = {.packet = packet.number, .length = size};

		memcpy(frame.bytes, data, size);
		if (k_msgq_put(&advert_frames, &frame, K_NO_WAIT) != 0) {
			atomic_inc(&advert_drops);
		}
	}
}

struct console_outputs {
	bool usb;
	uint32_t ble_session;
};

static void output_line(struct console_outputs outputs, const char *line)
{
	if (outputs.usb) {
		printk("%s", line);
	}
	if (outputs.ble_session != 0) {
		ble_console_write(outputs.ble_session, line);
	}
}

static __printf_like(2, 3) void output_printf(struct console_outputs outputs, const char *fmt, ...)
{
	char line[CONSOLE_LINE_SIZE];
	va_list args;

	va_start(args, fmt);
	vsnprintk(line, sizeof(line), fmt, args);
	va_end(args);
	output_line(outputs, line);
}

static void process_adverts(struct console_outputs outputs)
{
	struct advert_frame frame;

	for (int i = 0; i < 2 && k_msgq_get(&advert_frames, &frame, K_NO_WAIT) == 0; ++i) {
		struct meshcore_advert advert;

		if (!meshcore_decode_advert(frame.bytes, frame.length, &advert)) {
			rejected_adverts++;
			continue;
		}
		const bool added = discovery_record(&nodes, &advert);

		if (outputs.usb || outputs.ble_session != 0) {
			char key[MESHCORE_KEY_BYTES * 2 + 1];
			const char *path = advert.path == ADVERT_ZERO_HOP ? "zero-hop" :
				advert.path == ADVERT_FLOOD_RELAY ? "flood-relay" : "direct-path";

			bin2hex(advert.key, sizeof(advert.key), key, sizeof(key));
			output_printf(outputs,
				      "advert packet=%u node=%s name=\"%s\" role=%u path=%s hops=%u new=%d\n",
				      frame.packet, key, nodes.recent[0].name, nodes.recent[0].role,
				      path, advert.hops, added);
		}
	}
}

static const char *gps_status(const struct survey_state *status, int64_t now_ms)
{
	if (!device_is_ready(gps)) {
		return "offline";
	}

	switch (survey_fix_state(status, now_ms)) {
	case FIX_FRESH:
		return "fix";
	case FIX_STALE:
		return "stale";
	case FIX_UNAVAILABLE:
		return "no-fix";
	default:
		return "waiting";
	}
}

static void print_packet(struct console_outputs outputs, const struct observation *packet)
{
	char line[CONSOLE_LINE_SIZE];
	size_t used = snprintk(line, sizeof(line),
			       "packet=%u rx_ms=%lld bytes=%u rssi_dbm=%d snr_db=%d tagged=%d",
			       packet->number, (long long)packet->received_ms, packet->bytes,
			       packet->rssi_dbm, packet->snr_db, packet->tagged);

	if (packet->tagged) {
		const struct survey_fix *fix = &packet->fix;

		used += snprintk(line + used, sizeof(line) - used,
				 " fix_age_ms=%lld utc_ms=%u sats=%u hdop_x1000=%u quality=%u"
				 " lat_ndeg=%lld lon_ndeg=%lld",
				 (long long)(packet->received_ms - fix->acquired_ms), fix->utc_ms_of_day,
				 fix->satellites, fix->hdop_milli, fix->quality,
				 (long long)fix->latitude_ndeg, (long long)fix->longitude_ndeg);
	}
	used = MIN(used, sizeof(line) - 2);
	line[used++] = '\n';
	line[used] = '\0';
	output_line(outputs, line);
}

static int init_screen(void)
{
	if (!device_is_ready(screen) || !gpio_is_ready_dt(&backlight)) {
		return -ENODEV;
	}

	int rc = gpio_pin_configure_dt(&backlight, GPIO_OUTPUT_INACTIVE);

	if (rc == 0) {
		rc = cfb_framebuffer_init(screen);
	}
	if (rc != 0) {
		return rc;
	}

	/* Use Zephyr's 10x16 font so five readable rows fit the 160x80 panel. */
	const int count = cfb_get_numof_fonts(screen);

	for (int i = 0; i < count; ++i) {
		uint8_t width, height;

		if (cfb_get_font_size(screen, i, &width, &height) == 0 &&
		    width == 10 && height == 16) {
			return cfb_framebuffer_set_font(screen, i);
		}
	}
	return -ENOENT;
}

static int render_lines(const char *const *lines, size_t count)
{
	int rc = cfb_framebuffer_clear(screen, false);

	for (size_t i = 0; i < count && rc == 0; ++i) {
		rc = cfb_print(screen, lines[i], 0, i * 16);
	}
	return rc == 0 ? cfb_framebuffer_finalize(screen) : rc;
}

static int show_nodes(int radio_result, bool ble_streaming)
{
	char header[17];
	char rows[4][17] = {0};
	const char *lines[] = {header, rows[0], rows[1], rows[2], rows[3]};

	if (radio_result != 0) {
		snprintk(header, sizeof(header), "Radio error %d", radio_result);
	} else {
		snprintk(header, sizeof(header), "Nodes %u%s", (unsigned int)nodes.count,
			 ble_streaming ? " BT" : "");
	}
	if (nodes.count == 0 && radio_result == 0) {
		snprintk(rows[0], sizeof(rows[0]), "Awaiting advert");
	}
	for (size_t i = 0; i < MIN(nodes.count, ARRAY_SIZE(rows)); ++i) {
		const struct meshcore_advert *node = &nodes.recent[i];
		const char marker = node->path == ADVERT_ZERO_HOP ? '0' :
			node->path == ADVERT_FLOOD_RELAY ? 'R' : '?';

		if (node->name[0] != '\0') {
			snprintk(rows[i], sizeof(rows[i]), "%c %.14s", marker, node->name);
		} else {
			snprintk(rows[i], sizeof(rows[i]), "%c %02x%02x%02x%02x", marker,
				 node->key[0], node->key[1], node->key[2], node->key[3]);
		}
	}
	return render_lines(lines, ARRAY_SIZE(lines));
}

static int show_status(const struct survey_state *status, const char *gnss,
		       int radio_result, bool ble_streaming)
{
	char header[17];
	char radio_line[17];
	char gps_line[17];
	char count_line[17];
	char signal_line[20] = "Awaiting frame";

	if (radio_result == 0) {
		snprintk(radio_line, sizeof(radio_line), "Radio listening");
	} else {
		snprintk(radio_line, sizeof(radio_line), "Radio error %d", radio_result);
	}
	if (survey_fix_state(status, k_uptime_get()) == FIX_FRESH) {
		snprintk(gps_line, sizeof(gps_line), "Fix: %u sats", status->latest_fix.satellites);
	} else {
		snprintk(gps_line, sizeof(gps_line), "GPS %s", gnss);
	}
	snprintk(count_line, sizeof(count_line), "RX %u", status->latest_packet.number);
	if (status->latest_packet.number != 0) {
		snprintk(signal_line, sizeof(signal_line), "%d dBm %d dB",
			 status->latest_packet.rssi_dbm, status->latest_packet.snr_db);
	}
	snprintk(header, sizeof(header), "Mesh-Finder%s", ble_streaming ? " BT" : "");
	const char *const lines[] = {header, radio_line, gps_line, count_line, signal_line};
	return render_lines(lines, ARRAY_SIZE(lines));
}

static int show_pairing(int passkey)
{
	char code[17];
	const char *const lines[] = {"Bluetooth PIN", "", code, "", "Enter on iPhone"};

	snprintk(code, sizeof(code), "     %06d", passkey);
	return render_lines(lines, ARRAY_SIZE(lines));
}

int main(void)
{
	int config_result = -ENODEV;
	int rx_result = -ENODEV;
	const bool radio_ready = device_is_ready(radio);

	if (radio_ready) {
		config_result = lora_config(radio, &listen_config);
		if (config_result == 0) {
			rx_result = lora_recv_async(radio, receive_frame, NULL);
		}
	}
	const int radio_result = config_result == 0 ? rx_result : config_result;
	const int screen_init = init_screen();
	int screen_result = screen_init;
	const int ble_result = ble_console_init();
	bool panel_on = false;
	struct console_outputs previous = {0};
	int last_screen_passkey = -1;
	int64_t next_status_ms = 0;
	int64_t next_screen_ms = 0;

	while (true) {
		const int64_t now_ms = k_uptime_get();
		uint32_t dtr = 0;
		const struct console_outputs outputs = {
			.usb = device_is_ready(console) &&
				uart_line_ctrl_get(console, UART_LINE_CTRL_DTR, &dtr) == 0 && dtr != 0,
			.ble_session = ble_console_session(),
		};
		const bool console_open = outputs.usb || outputs.ble_session != 0;
		const bool new_listener = (outputs.usb && !previous.usb) ||
			(outputs.ble_session != 0 && outputs.ble_session != previous.ble_session);
		const int passkey = ble_console_passkey();
		const bool pairing_changed = passkey != last_screen_passkey;
		const bool refresh = pairing_changed ||
			(now_ms >= next_screen_ms && (passkey < 0 || screen_result != 0));

		if (outputs.usb) {
			ble_console_print_pairing_events();
		}

		if (refresh || (console_open && (new_listener || now_ms >= next_status_ms))) {
			k_spinlock_key_t key = k_spin_lock(&status_lock);
			const struct survey_state status = survey;

			k_spin_unlock(&status_lock, key);

			const char *const gnss = gps_status(&status, k_uptime_get());

			if (refresh) {
				next_screen_ms = now_ms + 1000;
				const int previous_screen_result = screen_result;

				if (screen_init == 0) {
					if (passkey >= 0) {
						screen_result = show_pairing(passkey);
					} else if (atomic_get(&status_page)) {
						screen_result = show_status(&status, gnss, radio_result,
									    outputs.ble_session != 0);
					} else {
						screen_result = show_nodes(radio_result, outputs.ble_session != 0);
					}
					if (screen_result == 0 && !panel_on) {
						screen_result = display_blanking_off(screen);
						if (screen_result == 0) {
							screen_result = gpio_pin_set_dt(&backlight, 1);
							panel_on = screen_result == 0;
						}
					}
				}
				if (IS_ENABLED(CONFIG_MESH_FINDER_PAIRING_DEBUG) && outputs.usb &&
				    (pairing_changed || (passkey >= 0 && screen_result != previous_screen_result))) {
					printk("BLE pairing_screen active=%d rc=%d\n", passkey >= 0, screen_result);
				}
				last_screen_passkey = passkey;
			}

			if (console_open && (new_listener || now_ms >= next_status_ms)) {
				next_status_ms = now_ms + 5000;
				output_printf(outputs,
					      "Mesh-Finder stage=4 mode=rx-only t_ms=%lld ready=%d config=%d rx=%d"
					      " frames=%u tagged=%u gnss=%s gnss_updates=%u sats=%u"
					      " screen=%d console_drops=%ld nodes=%u advert_drops=%ld rejected_adverts=%u"
					      " ble=%d ble_drops=%ld\n",
					      (long long)now_ms, radio_ready, config_result, rx_result,
					      status.latest_packet.number, status.tagged_packets, gnss,
					      status.gnss_updates, status.latest_fix.satellites,
					      screen_result, (long)atomic_get(&console_drops),
					      (unsigned int)nodes.count, (long)atomic_get(&advert_drops),
					      rejected_adverts, ble_result, ble_console_drops());
			}
		}

		process_adverts(outputs);
		struct observation packet;

		for (int i = 0; i < 8 && k_msgq_get(&console_packets, &packet, K_NO_WAIT) == 0; ++i) {
			if (console_open) {
				print_packet(outputs, &packet);
			}
		}
		previous = outputs;
		ble_console_wait_for_pairing_change();
	}
}

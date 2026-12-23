#include <errno.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gnss.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/lora.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "survey.h"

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

static struct k_spinlock status_lock;
static struct survey_state survey;
static atomic_t console_drops;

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

static void print_packet(const struct observation *packet)
{
	printk("packet=%u rx_ms=%lld bytes=%u rssi_dbm=%d snr_db=%d tagged=%d",
	       packet->number, (long long)packet->received_ms, packet->bytes, packet->rssi_dbm,
	       packet->snr_db, packet->tagged);
	if (packet->tagged) {
		const struct survey_fix *fix = &packet->fix;

		printk(" fix_age_ms=%lld utc_ms=%u sats=%u hdop_x1000=%u quality=%u"
		       " lat_ndeg=%lld lon_ndeg=%lld",
		       (long long)(packet->received_ms - fix->acquired_ms), fix->utc_ms_of_day,
		       fix->satellites, fix->hdop_milli, fix->quality,
		       (long long)fix->latitude_ndeg, (long long)fix->longitude_ndeg);
	}
	printk("\n");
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

static int update_screen(const struct survey_state *status, const char *gnss,
			 int radio_result)
{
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
	const char *const lines[] = {"Mesh-Finder", radio_line, gps_line, count_line, signal_line};
	int rc = cfb_framebuffer_clear(screen, false);

	for (size_t i = 0; i < ARRAY_SIZE(lines) && rc == 0; ++i) {
		rc = cfb_print(screen, lines[i], 0, i * 16);
	}
	return rc == 0 ? cfb_framebuffer_finalize(screen) : rc;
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
	int screen_result = init_screen();
	bool panel_on = false;
	bool console_was_open = false;
	int64_t next_status_ms = 0;
	int64_t next_screen_ms = 0;

	while (true) {
		const int64_t now_ms = k_uptime_get();
		uint32_t dtr = 0;
		const bool console_open = device_is_ready(console) &&
			uart_line_ctrl_get(console, UART_LINE_CTRL_DTR, &dtr) == 0 && dtr != 0;

		if (now_ms >= next_screen_ms || (console_open &&
		    (!console_was_open || now_ms >= next_status_ms))) {
			k_spinlock_key_t key = k_spin_lock(&status_lock);
			const struct survey_state status = survey;

			k_spin_unlock(&status_lock, key);

			const char *const gnss = gps_status(&status, k_uptime_get());

			if (now_ms >= next_screen_ms) {
				next_screen_ms = now_ms + 1000;
				if (screen_result == 0) {
					screen_result = update_screen(&status, gnss, radio_result);
					if (screen_result == 0 && !panel_on) {
						screen_result = display_blanking_off(screen);
						if (screen_result == 0) {
							screen_result = gpio_pin_set_dt(&backlight, 1);
							panel_on = screen_result == 0;
						}
					}
				}
			}

			if (console_open && (!console_was_open || now_ms >= next_status_ms)) {
				next_status_ms = now_ms + 5000;
				printk("Mesh-Finder stage=3 mode=rx-only t_ms=%lld ready=%d config=%d rx=%d"
				       " frames=%u tagged=%u gnss=%s gnss_updates=%u sats=%u"
				       " screen=%d console_drops=%ld\n",
				       (long long)now_ms, radio_ready, config_result, rx_result,
				       status.latest_packet.number, status.tagged_packets, gnss,
				       status.gnss_updates, status.latest_fix.satellites,
				       screen_result, (long)atomic_get(&console_drops));
			}
		}

		struct observation packet;

		for (int i = 0; i < 8 && k_msgq_get(&console_packets, &packet, K_NO_WAIT) == 0; ++i) {
			if (console_open) {
				print_packet(&packet);
			}
		}
		console_was_open = console_open;
		k_sleep(K_MSEC(100));
	}
}

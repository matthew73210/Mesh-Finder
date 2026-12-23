#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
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
#include <zephyr/random/random.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/printk.h>

#include "survey.h"
#include "discovery.h"
#include "ble_console.h"
#include "active.h"
#include "board_power.h"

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
	.tx_power = -9,
	.tx = false,
	.public_network = false,
	.packet_crc_disable = false,
};

K_MSGQ_DEFINE(console_packets, sizeof(struct observation), 32, 8);

struct advert_frame {
	uint32_t packet;
	int64_t received_ms;
	int16_t rssi;
	int8_t snr;
	uint16_t length;
	uint8_t bytes[MESHCORE_ADVERT_MAX_BYTES];
};

K_MSGQ_DEFINE(advert_frames, sizeof(struct advert_frame), 8, 4);

static struct k_spinlock status_lock;
static struct survey_state survey;
static struct discovery nodes;
static atomic_t console_drops;
static atomic_t advert_drops;
static bool sleep_requested;
static uint32_t rejected_adverts;

enum screen_page { PAGE_NODES, PAGE_STATUS, PAGE_DISCOVER, PAGE_PING, PAGE_SLEEP };
enum button_action { BUTTON_NEXT, BUTTON_SELECT };

#define USER_HOLD_MS DT_PROP(DT_ALIAS(survey_button_events), long_delay_ms)

K_MSGQ_DEFINE(button_actions, sizeof(enum button_action), 8, 4);
static atomic_t button_held;
static atomic_t button_activity;
static atomic_t button_started_ms;
static atomic_t button_confirmed;

static struct {
	enum screen_page page;
	enum screen_page normal_page;
	size_t target_count;
	size_t target_index;
	uint8_t target_keys[DISCOVERY_CAPACITY][MESHCORE_KEY_BYTES];
	char feedback[17];
	int64_t feedback_until_ms;
	int64_t menu_until_ms;
	unsigned int menu_timeout_s;
	bool dirty;
	bool panel_on;
} ui = {.menu_timeout_s = CONFIG_MESH_FINDER_MENU_TIMEOUT_S};

static int show_normal(int radio_result, bool ble_streaming);

enum exchange_kind { EXCHANGE_IDLE, EXCHANGE_DISCOVER, EXCHANGE_PING };

static struct {
	enum exchange_kind kind;
	uint32_t tag;
	uint32_t replies;
	int64_t tx_ms;
	int64_t until_ms;
	int64_t next_tx_ms;
	struct active_probe probe;
} exchange;

static void page_button(struct input_event *event, void *user_data)
{
	ARG_UNUSED(user_data);

	if (event->type != INPUT_EV_KEY ||
	    (event->code != INPUT_KEY_A && event->code != INPUT_KEY_ENTER)) {
		return;
	}
	if (event->value != 0) {
		if (event->code == INPUT_KEY_ENTER) {
			atomic_set(&button_confirmed, 1);
		}
		return;
	}
	const enum button_action action = event->code == INPUT_KEY_ENTER ? BUTTON_SELECT : BUTTON_NEXT;

	k_msgq_put(&button_actions, &action, K_NO_WAIT);
}

INPUT_CALLBACK_DEFINE(DEVICE_DT_GET(DT_ALIAS(survey_button_events)), page_button, NULL);

static void raw_button(struct input_event *event, void *user_data)
{
	ARG_UNUSED(user_data);
	if (event->type == INPUT_EV_KEY && event->code == INPUT_KEY_0) {
		if (event->value != 0) {
			atomic_set(&button_started_ms, k_uptime_get_32());
		}
		atomic_set(&button_confirmed, 0);
		atomic_set(&button_held, event->value != 0);
		atomic_set(&button_activity, 1);
	}
}

INPUT_CALLBACK_DEFINE(DEVICE_DT_GET(DT_ALIAS(survey_buttons)), raw_button, NULL);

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

	if (meshcore_advert_candidate(data, size) || active_reply_candidate(data, size)) {
		struct advert_frame frame = {
			.packet = packet.number, .received_ms = received_ms,
			.rssi = rssi, .snr = snr, .length = size,
		};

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

static void finish_exchange(void)
{
	active_clear_probe(&exchange.probe);
	exchange.kind = EXCHANGE_IDLE;
}

static void set_feedback(const char *text)
{
	snprintk(ui.feedback, sizeof(ui.feedback), "%s", text);
	ui.feedback_until_ms = k_uptime_get() + 5000;
	ui.dirty = true;
}

static bool on_action_page(void)
{
	return ui.page == PAGE_DISCOVER || ui.page == PAGE_PING || ui.page == PAGE_SLEEP;
}

static void reset_menu_timer(int64_t now)
{
	ui.menu_until_ms = now + (int64_t)ui.menu_timeout_s * 1000;
}

static void return_to_normal(enum screen_page page)
{
	ui.normal_page = page;
	ui.page = page;
	ui.dirty = true;
}

static void check_menu_timeout(int64_t now, bool activity, bool held)
{
	if (!on_action_page()) {
		return;
	}
	if (activity) {
		reset_menu_timer(now);
	} else if (!held && now >= ui.menu_until_ms) {
		return_to_normal(ui.normal_page);
	}
}

static void process_active_reply(struct console_outputs outputs, const struct advert_frame *frame)
{
	if (exchange.kind == EXCHANGE_IDLE || frame->received_ms < exchange.tx_ms ||
	    frame->received_ms > exchange.until_ms) {
		return;
	}
	if (exchange.kind == EXCHANGE_DISCOVER) {
		struct meshcore_advert node;
		int remote_snr;

		if (!active_decode_discovery(frame->bytes, frame->length, exchange.tag, &node,
					     &remote_snr)) {
			return;
		}
		const bool added = discovery_record(&nodes, &node);
		char key[MESHCORE_KEY_BYTES * 2 + 1];

		bin2hex(node.key, sizeof(node.key), key, sizeof(key));
		exchange.replies++;
		output_printf(outputs,
			      "discover_reply packet=%u node=%s role=%u new=%d path=zero-hop "
			      "local_rssi_dbm=%d local_snr_db=%d remote_snr_qdb=%d\n",
			      frame->packet, key, node.role, added, frame->rssi, frame->snr, remote_snr);
	} else {
		struct active_reply reply;

		if (!active_decode_ping(&exchange.probe, frame->bytes, frame->length, &reply)) {
			return;
		}
		char key[MESHCORE_KEY_BYTES * 2 + 1];

		bin2hex(exchange.probe.target, sizeof(exchange.probe.target), key, sizeof(key));
		output_printf(outputs,
			      "ping_reply packet=%u node=%s rtt_ms=%lld peer_clock=%u peer_status=%u "
			      "path=zero-hop local_rssi_dbm=%d local_snr_db=%d\n",
			      frame->packet, key, (long long)(frame->received_ms - exchange.tx_ms),
			      reply.clock, reply.status, frame->rssi, frame->snr);
		set_feedback("Ping reply");
		finish_exchange();
	}
}

static void process_adverts(struct console_outputs outputs)
{
	struct advert_frame frame;

	for (int i = 0; i < 2 && k_msgq_get(&advert_frames, &frame, K_NO_WAIT) == 0; ++i) {
		struct meshcore_advert advert;

		if (active_reply_candidate(frame.bytes, frame.length)) {
			process_active_reply(outputs, &frame);
			continue;
		}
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

static void send_request(struct console_outputs outputs, const uint8_t *target, int *rx_result)
{
	return_to_normal(target != NULL ? PAGE_STATUS : PAGE_NODES);
	const int64_t now = k_uptime_get();
	k_spinlock_key_t lock = k_spin_lock(&status_lock);
	const struct observation last = survey.latest_packet;

	k_spin_unlock(&status_lock, lock);
	if (*rx_result != 0 || exchange.kind != EXCHANGE_IDLE ||
	    now < exchange.next_tx_ms || (last.number != 0 && now - last.received_ms < 750)) {
		if (*rx_result != 0) {
			output_printf(outputs, "request blocked=radio-unavailable rx=%d\n", *rx_result);
			set_feedback("Radio error");
		} else if (now < exchange.next_tx_ms) {
			const long long remaining = exchange.next_tx_ms - now;

			output_printf(outputs, "request blocked=cooldown remaining_ms=%lld\n", remaining);
			set_feedback("TX blocked");
		} else {
			output_line(outputs, "request blocked=radio-busy\n");
			set_feedback("Radio busy");
		}
		return;
	}
	uint8_t frame[ACTIVE_PING_BYTES];
	size_t size;
	uint32_t tag;

	if (sys_csrand_get(&tag, sizeof(tag)) != 0) {
		output_line(outputs, "request error=random\n");
		set_feedback("Random error");
		return;
	}
	if (target != NULL) {
		if (active_ping_request(&exchange.probe, frame, target, tag) != 0) {
			output_line(outputs, "request error=ping-encode\n");
			set_feedback("Ping error");
			return;
		}
		size = ACTIVE_PING_BYTES;
	} else {
		active_discover_request(frame, tag);
		size = ACTIVE_DISCOVER_BYTES;
	}
	const uint32_t airtime = lora_airtime(radio, size);

	if (airtime == 0 || airtime > 1000) {
		finish_exchange();
		output_line(outputs, "request error=airtime\n");
		set_feedback("Airtime error");
		return;
	}
	set_feedback(target != NULL ? "Sending ping" : "Sending discover");
	if (ui.panel_on && ble_console_passkey() < 0) {
		show_normal(*rx_result, outputs.ble_session != 0);
	}
	int tx_result = lora_recv_async(radio, NULL, NULL);

	if (tx_result == 0) {
		tx_result = board_radio_tx_path(true);
	}
	if (tx_result == 0) {
		tx_result = lora_send(radio, frame, size);
	}
	exchange.tx_ms = k_uptime_get();
	exchange.next_tx_ms = exchange.tx_ms + 60000;
	*rx_result = board_radio_tx_path(false);
	if (*rx_result == 0) {
		*rx_result = lora_recv_async(radio, receive_frame, NULL);
	}
	if (tx_result == 0 && *rx_result == 0) {
		exchange.kind = target != NULL ? EXCHANGE_PING : EXCHANGE_DISCOVER;
		exchange.tag = tag;
		exchange.replies = 0;
		exchange.until_ms = exchange.tx_ms + (target != NULL ? 10000 : 25000);
		set_feedback(target != NULL ? "Ping waiting" : "Discovering");
	} else {
		finish_exchange();
		set_feedback("Radio error");
	}
	output_printf(outputs, "%s_tx tag=%u airtime_ms=%u tx=%d rx=%d\n",
		      target != NULL ? "ping" : "discover", tag, airtime, tx_result, *rx_result);
}

static void start_ping(struct console_outputs outputs, const struct meshcore_advert *node,
		       const char *source, int *rx_result)
{
	if (node->role != ACTIVE_ROLE_REPEATER) {
		output_printf(outputs, "ping error=incompatible-role role=%u\n", node->role);
		set_feedback("Not a repeater");
		return;
	}
	char key[MESHCORE_KEY_BYTES * 2 + 1];

	bin2hex(node->key, sizeof(node->key), key, sizeof(key));
	output_printf(outputs, "ping_target node=%s via=%s\n", key, source);
	send_request(outputs, node->key, rx_result);
}

static void process_command(struct console_outputs outputs, char *text, int *rx_result)
{
	const char *argument = command_split(&text);

	if (*text == '\0') {
		return;
	}
	if (strcmp(text, "ping") == 0) {
		const struct meshcore_advert *target;
		const int result = command_find_target(&nodes, argument, &target);

		if (result == 0) {
			start_ping(outputs, target, "ble", rx_result);
		} else {
			const char *reason = result == -EINVAL ? "malformed-key" :
				result == -EEXIST ? "ambiguous-target" : "unknown-node";

			output_printf(outputs, "ping error=%s arg_bytes=%u\n",
				      reason, (unsigned int)strlen(argument));
		}
	} else if (strcmp(text, "menu-timeout") == 0) {
		if (*argument != '\0') {
			const size_t digits = strspn(argument, "0123456789");
			const unsigned long seconds = digits <= 3 ? strtoul(argument, NULL, 10) : 0;

			if (argument[digits] != '\0' || seconds < 2 || seconds > 120) {
				output_line(outputs, "menu-timeout error=seconds-out-of-range allowed=2-120\n");
				return;
			}
			ui.menu_timeout_s = (unsigned int)seconds;
			if (on_action_page()) {
				reset_menu_timer(k_uptime_get());
			}
		}
		output_printf(outputs, "menu_timeout_s=%u\n", ui.menu_timeout_s);
	} else if (*argument != '\0') {
		output_line(outputs, "command error=unexpected-argument\n");
	} else if (strcmp(text, "discover") == 0) {
		send_request(outputs, NULL, rx_result);
	} else if (strcmp(text, "nodes") == 0) {
		output_printf(outputs, "nodes count=%u\n", (unsigned int)nodes.count);
		for (size_t i = 0; i < nodes.count; ++i) {
			const struct meshcore_advert *node = &nodes.recent[i];
			char key[MESHCORE_KEY_BYTES * 2 + 1];

			bin2hex(node->key, sizeof(node->key), key, sizeof(key));
			output_printf(outputs, "node=%s name=\"%s\" role=%u signed_advert=%d\n",
				      key, node->name, node->role, node->signed_advert);
		}
	} else if (strcmp(text, "sleep") == 0) {
		sleep_requested = true;
	} else {
		output_line(outputs,
			    "commands: discover, nodes, ping <key or name>, sleep, menu-timeout [seconds]\n");
	}
}

static const struct meshcore_advert *selected_repeater(void)
{
	if (ui.target_index < ui.target_count) {
		for (size_t i = 0; i < nodes.count; ++i) {
			const struct meshcore_advert *node = &nodes.recent[i];

			if (node->role == ACTIVE_ROLE_REPEATER &&
			    memcmp(node->key, ui.target_keys[ui.target_index], sizeof(node->key)) == 0) {
				return node;
			}
		}
	}
	return NULL;
}

static void open_ping_page(void)
{
	ui.target_count = 0;
	ui.target_index = 0;
	for (size_t i = 0; i < nodes.count; ++i) {
		const struct meshcore_advert *node = &nodes.recent[i];

		if (node->role == ACTIVE_ROLE_REPEATER) {
			memcpy(ui.target_keys[ui.target_count++], node->key, sizeof(node->key));
		}
	}
	ui.page = PAGE_PING;
}

static void process_button(enum button_action button, struct console_outputs outputs, int *rx_result)
{
	ui.dirty = true;
	reset_menu_timer(k_uptime_get());
	if (button == BUTTON_NEXT) {
		switch (ui.page) {
		case PAGE_NODES:
			return_to_normal(PAGE_STATUS);
			break;
		case PAGE_STATUS:
			ui.page = PAGE_DISCOVER;
			break;
		case PAGE_DISCOVER:
			open_ping_page();
			break;
		case PAGE_PING:
			if (ui.target_index + 1 < ui.target_count) {
				ui.target_index++;
			} else {
				ui.page = PAGE_SLEEP;
			}
			break;
		case PAGE_SLEEP:
			return_to_normal(PAGE_NODES);
			break;
		}
		return;
	}
	switch (ui.page) {
	case PAGE_DISCOVER:
		output_line(outputs, "discover_start via=button\n");
		send_request(outputs, NULL, rx_result);
		break;
	case PAGE_PING: {
		const struct meshcore_advert *node = selected_repeater();

		if (node != NULL) {
			start_ping(outputs, node, "button", rx_result);
		} else {
			return_to_normal(PAGE_STATUS);
			set_feedback(ui.target_count != 0 ? "Node expired" : "No repeaters");
			if (ui.target_count != 0) {
				output_line(outputs, "ping error=unknown-node via=button\n");
			}
		}
		break;
	}
	case PAGE_SLEEP:
		return_to_normal(PAGE_STATUS);
		sleep_requested = true;
		break;
	case PAGE_NODES:
	case PAGE_STATUS:
		break;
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

static void format_cooldown(char line[17], int64_t now)
{
	const int64_t remaining = exchange.next_tx_ms - now;

	line[0] = '\0';
	if (remaining > 0) {
		snprintk(line, 17, "TX in %u s", DIV_ROUND_UP((uint32_t)remaining, 1000U));
	}
}

static int render_normal_lines(const char *lines[5])
{
	const int64_t now = k_uptime_get();
	const char *notice = now < ui.feedback_until_ms ? ui.feedback : NULL;
	char cooldown[17];
	size_t row = 4;

	if (notice == NULL && exchange.kind != EXCHANGE_IDLE) {
		notice = exchange.kind == EXCHANGE_DISCOVER ? "Discovering" : "Ping waiting";
	}
	format_cooldown(cooldown, now);
	if (cooldown[0] != '\0') {
		lines[row--] = cooldown;
	}
	if (notice != NULL) {
		lines[row] = notice;
	}
	return render_lines(lines, 5);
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
	return render_normal_lines(lines);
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
	const char *lines[] = {header, radio_line, gps_line, count_line, signal_line};

	return render_normal_lines(lines);
}

static int show_normal(int radio_result, bool ble_streaming)
{
	if (ui.page == PAGE_NODES) {
		return show_nodes(radio_result, ble_streaming);
	}
	k_spinlock_key_t lock = k_spin_lock(&status_lock);
	const struct survey_state status = survey;

	k_spin_unlock(&status_lock, lock);
	return show_status(&status, gps_status(&status, k_uptime_get()), radio_result, ble_streaming);
}

static int show_pairing(int passkey)
{
	char code[17];
	const char *const lines[] = {"Bluetooth PIN", "", code, "", "Enter on iPhone"};

	snprintk(code, sizeof(code), "     %06d", passkey);
	return render_lines(lines, ARRAY_SIZE(lines));
}

static void format_hold_hint(char hint[17], bool can_run)
{
	if (!can_run) {
		snprintk(hint, 17, "Tap next");
	} else if (!atomic_get(&button_held)) {
		snprintk(hint, 17, "Tap next/Hold OK");
	} else if (atomic_get(&button_confirmed)) {
		snprintk(hint, 17, "Release to run");
	} else {
		const uint32_t elapsed = k_uptime_get_32() - (uint32_t)atomic_get(&button_started_ms);
		const unsigned int tenths = MIN(elapsed, (uint32_t)USER_HOLD_MS) / 100U;

		snprintk(hint, 17, "Hold %u.%u/%u.%us", tenths / 10U, tenths % 10U,
			 USER_HOLD_MS / 1000U, (USER_HOLD_MS / 100U) % 10U);
	}
}

static int show_action_page(void)
{
	const bool ping = ui.page == PAGE_PING;
	const struct meshcore_advert *node = ping ? selected_repeater() : NULL;
	const char *title = ping ? "Ping repeater" :
		ui.page == PAGE_DISCOVER ? "Discover" : "Sleep";
	char label[17] = "";
	char detail[17] = "";
	char cooldown[17];
	char hint[17];

	if (node != NULL) {
		char key[9];

		bin2hex(node->key, 4, key, sizeof(key));
		snprintk(label, sizeof(label), "%.16s", node->name[0] ? node->name : key);
		snprintk(detail, sizeof(detail), "Key %s", key);
	} else if (ping) {
		snprintk(label, sizeof(label), "%s", ui.target_count == 0 ? "No repeaters" : "Node expired");
	}
	const char *const lines[] = {title, label, detail, cooldown, hint};

	format_cooldown(cooldown, k_uptime_get());
	format_hold_hint(hint, !ping || node != NULL);
	return render_lines(lines, ARRAY_SIZE(lines));
}

static void put_to_sleep(struct console_outputs outputs, bool screen_ready)
{
	return_to_normal(PAGE_STATUS);
	output_line(outputs, "sleep entering=system-off wake=USER\n");
	if (screen_ready) {
		const char *const lines[] = {"Sleeping", "Press USER", "to wake"};

		render_lines(lines, ARRAY_SIZE(lines));
	}
	k_sleep(K_MSEC(400));
	const int result = board_arm_wake();

	if (result != 0) {
		output_printf(outputs, "sleep error=%d\n", result);
		set_feedback("Sleep blocked");
		return;
	}
	finish_exchange();
	if (device_is_ready(radio)) {
		lora_recv_async(radio, NULL, NULL);
		board_radio_tx_path(false);
	}
	if (screen_ready) {
		gpio_pin_set_dt(&backlight, 0);
		display_blanking_on(screen);
	}
	board_power_off();
}

int main(void)
{
	int config_result = -ENODEV;
	int rx_result = -ENODEV;
	const bool radio_ready = device_is_ready(radio);

	if (radio_ready) {
		config_result = board_radio_path_init();
		if (config_result == 0) {
			config_result = lora_config(radio, &listen_config);
		}
		if (config_result == 0) {
			rx_result = lora_recv_async(radio, receive_frame, NULL);
		}
	}
	const int screen_init = init_screen();
	int screen_result = screen_init;
	const int ble_result = ble_console_init();
	struct console_outputs previous = {0};
	int last_screen_passkey = -1;
	int64_t next_status_ms = 0;
	int64_t next_screen_ms = 0;
	int64_t next_rx_retry_ms = 0;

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
		enum button_action button;
		const bool button_pressed = k_msgq_get(&button_actions, &button, K_NO_WAIT) == 0;
		const bool raw_activity = atomic_set(&button_activity, 0) != 0;

		if (config_result == 0 && rx_result != 0 && now_ms >= next_rx_retry_ms) {
			next_rx_retry_ms = now_ms + 1000;
			rx_result = board_radio_tx_path(false);
			if (rx_result == 0) {
				rx_result = lora_recv_async(radio, receive_frame, NULL);
			}
		}

		if (outputs.usb) {
			ble_console_print_pairing_events();
		}
		if (button_pressed && passkey < 0 && screen_result == 0) {
			process_button(button, outputs, &rx_result);
		}
		const bool held = atomic_get(&button_held) != 0;
		check_menu_timeout(now_ms, raw_activity, held);
		const bool refresh = pairing_changed ||
			(passkey < 0 && (ui.dirty || (raw_activity && on_action_page()))) ||
			(now_ms >= next_screen_ms && (passkey < 0 || screen_result != 0));
		const int radio_result = config_result == 0 ? rx_result : config_result;

		if (refresh || (console_open && (new_listener || now_ms >= next_status_ms))) {
			k_spinlock_key_t key = k_spin_lock(&status_lock);
			const struct survey_state status = survey;

			k_spin_unlock(&status_lock, key);

			const char *const gnss = gps_status(&status, k_uptime_get());

			if (refresh) {
				next_screen_ms = now_ms + (passkey < 0 && on_action_page() && held ? 100 : 1000);
				const int previous_screen_result = screen_result;

				if (passkey < 0) {
					ui.dirty = false;
				}
				if (screen_init == 0) {
					if (passkey >= 0) {
						screen_result = show_pairing(passkey);
					} else if (on_action_page()) {
						screen_result = show_action_page();
					} else if (ui.page == PAGE_STATUS) {
						screen_result = show_status(&status, gnss, radio_result,
									    outputs.ble_session != 0);
					} else {
						screen_result = show_nodes(radio_result, outputs.ble_session != 0);
					}
					if (screen_result == 0 && !ui.panel_on) {
						screen_result = display_blanking_off(screen);
						if (screen_result == 0) {
							screen_result = gpio_pin_set_dt(&backlight, 1);
							ui.panel_on = screen_result == 0;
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
					      "Mesh-Finder stage=5 mode=on-demand t_ms=%lld ready=%d config=%d rx=%d"
					      " frames=%u tagged=%u gnss=%s gnss_updates=%u sats=%u"
					      " screen=%d console_drops=%ld nodes=%u advert_drops=%ld rejected_adverts=%u"
					      " ble=%d ble_drops=%ld command_drops=%ld controls=pages menu_timeout_s=%u\n",
					      (long long)now_ms, radio_ready, config_result, rx_result,
					      status.latest_packet.number, status.tagged_packets, gnss,
					      status.gnss_updates, status.latest_fix.satellites,
					      screen_result, (long)atomic_get(&console_drops),
					      (unsigned int)nodes.count, (long)atomic_get(&advert_drops),
					      rejected_adverts, ble_result, ble_console_drops(),
					      ble_console_command_drops(), ui.menu_timeout_s);
			}
		}

		process_adverts(outputs);
		if (exchange.kind != EXCHANGE_IDLE && k_uptime_get() >= exchange.until_ms) {
			if (exchange.kind == EXCHANGE_DISCOVER) {
				output_printf(outputs, "discover_done replies=%u\n", exchange.replies);
				set_feedback("Discovery done");
			} else {
				output_line(outputs, "ping timeout=no-matching-direct-reply\n");
				set_feedback("Ping timeout");
			}
			finish_exchange();
		}
		struct observation packet;

		for (int i = 0; i < 8 && k_msgq_get(&console_packets, &packet, K_NO_WAIT) == 0; ++i) {
			if (console_open) {
				print_packet(outputs, &packet);
			}
		}
		struct console_command command;

		if (!sleep_requested && ble_console_read_command(&command) &&
		    command.session == outputs.ble_session && command.session == ble_console_session()) {
			process_command(outputs, command.text, &rx_result);
		}
		if (sleep_requested) {
			sleep_requested = false;
			put_to_sleep(outputs, screen_init == 0);
			next_screen_ms = 0;
		}
		previous = outputs;
		if (!ui.dirty || ble_console_passkey() >= 0) {
			ble_console_wait_for_pairing_change();
		}
	}
}

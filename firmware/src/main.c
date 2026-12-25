#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/device.h>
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
#include "history.h"
#include "diag_log.h"
#include "satellites.h"
#include "field_display.h"
#include "tracker_position.h"

static const struct device *const radio = DEVICE_DT_GET(DT_ALIAS(lora0));
static const struct device *const gps = DEVICE_DT_GET(DT_ALIAS(survey_gnss));
static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct device *const screen = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static const struct gpio_dt_spec backlight =
	GPIO_DT_SPEC_GET(DT_ALIAS(survey_backlight), gpios);

static struct lora_modem_config listen_config = {
	.frequency = CONFIG_MESH_FINDER_RADIO_FREQUENCY_HZ,
	.bandwidth = BW_62_KHZ,
	.datarate = SF_8,
	.coding_rate = CR_4_5,
	.preamble_len = 32,
	.tx_power = CONFIG_MESH_FINDER_RADIO_TX_POWER_DBM,
	.tx = false,
	.public_network = false,
	.packet_crc_disable = false,
};

struct received_frame {
	struct observation packet;
	uint16_t length;
	uint8_t bytes[MESHCORE_ADVERT_MAX_BYTES];
};

K_MSGQ_DEFINE(received_frames, sizeof(struct received_frame), 32, 8);

static struct k_spinlock status_lock;
static struct survey_state survey;
static struct discovery nodes;
static atomic_t console_drops;
static atomic_t advert_drops;
static bool sleep_requested;
static uint32_t rejected_adverts;
static uint32_t storage_errors;
static int storage_status;
static int diag_storage_status;
static uint32_t diag_errors;
static int64_t next_diag_ms;
static int gnss_start_status;

enum screen_page {
	PAGE_NODES, PAGE_STATUS, PAGE_GPS, PAGE_POSITION, PAGE_MOTION,
	PAGE_SATELLITES, PAGE_PACKETS, PAGE_DISCOVER, PAGE_PING, PAGE_TRACK, PAGE_SLEEP,
	PAGE_TRACKER, PAGE_TRACK_MAP, PAGE_REPEATERS, PAGE_CONFIRM
};
enum button_action { BUTTON_NEXT, BUTTON_SELECT };

#define USER_HOLD_MS DT_PROP(DT_ALIAS(survey_button_events), long_delay_ms)
#define TRACK_INTERVAL_MS 20000
#define MANUAL_TX_COOLDOWN_MS 60000

K_MSGQ_DEFINE(button_actions, sizeof(enum button_action), 8, 4);
static atomic_t button_held;
static atomic_t button_activity;
static atomic_t button_started_ms;
static atomic_t button_confirmed;

static struct {
	enum screen_page page;
	enum screen_page normal_page;
	bool track_selection;
	size_t target_count;
	size_t target_index;
	size_t satellite_index;
	uint8_t target_keys[DISCOVERY_CAPACITY][MESHCORE_KEY_BYTES];
	char feedback[17];
	int64_t feedback_until_ms;
	int64_t menu_until_ms;
	unsigned int menu_timeout_s;
	bool dirty;
	bool panel_on;
} ui = {.menu_timeout_s = CONFIG_MESH_FINDER_MENU_TIMEOUT_S};

struct console_outputs;
static int show_normal(int radio_result, bool ble_streaming);
static int show_tracker(int radio_result);
static int show_track_map(const struct survey_fix *fix, const char *gnss);
static int show_action_page(void);
static void format_hold_hint(char hint[20], const char *idle, const char *ready);
static void draw_hold_footer(const char *idle, const char *ready);
static void field_header(const char *title, const char *detail);
static const char *gps_status(const struct survey_state *status, int64_t now_ms);
static void log_tracker_event(uint8_t event);
static bool data_export_active(void);

enum exchange_kind { EXCHANGE_IDLE, EXCHANGE_DISCOVER, EXCHANGE_PING };

static struct {
	enum exchange_kind kind;
	uint32_t tag;
	uint32_t replies;
	int64_t tx_ms;
	int64_t until_ms;
	int64_t last_tx_start_ms;
	bool tx_attempted;
	bool tracked;
	struct active_probe probe;
} exchange;

static struct {
	bool enabled;
	uint8_t key[MESHCORE_KEY_BYTES];
	char name[sizeof(((struct meshcore_advert *)0)->name)];
	int64_t next_ping_ms;
	uint32_t sent;
	uint32_t replies;
	int last_rssi;
	int last_snr;
	struct track_position position;
} tracker;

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
		.altitude_mm = data->nav_data.altitude,
		.geoid_mm = data->info.geoid_separation,
		.speed_mm_s = data->nav_data.speed,
		.bearing_mdeg = data->nav_data.bearing,
		.status = data->info.fix_status,
		.utc_day = data->utc.month_day,
		.utc_month = data->utc.month,
		.utc_year = data->utc.century_year,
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

	struct received_frame frame = {.packet = packet};

	if (meshcore_advert_candidate(data, size) || active_reply_candidate(data, size)) {
		frame.length = size;
		memcpy(frame.bytes, data, size);
	}
	if (k_msgq_put(&received_frames, &frame, K_NO_WAIT) != 0) {
		atomic_inc(&console_drops);
		if (frame.length != 0) {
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
	exchange.tracked = false;
}

static void set_feedback(const char *text)
{
	snprintk(ui.feedback, sizeof(ui.feedback), "%s", text);
	ui.feedback_until_ms = k_uptime_get() + 5000;
	ui.dirty = true;
}

static bool in_target_picker(void)
{
	return ui.page == PAGE_REPEATERS || ui.page == PAGE_CONFIRM;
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
	if (!in_target_picker()) {
		return;
	}
	if (activity) {
		reset_menu_timer(now);
	} else if (!held && now >= ui.menu_until_ms) {
		return_to_normal(ui.normal_page);
	}
}

static void process_active_reply(struct console_outputs outputs, const struct received_frame *frame,
				 struct evidence *evidence)
{
	if (exchange.kind == EXCHANGE_IDLE || frame->packet.received_ms < exchange.tx_ms ||
	    frame->packet.received_ms > exchange.until_ms) {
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
		evidence->kind = EVIDENCE_DISCOVERY;
		evidence->path = ADVERT_ZERO_HOP;
		evidence->remote_snr_qdb = remote_snr;
		memcpy(evidence->key, node.key, sizeof(evidence->key));
		output_printf(outputs,
			      "discover_reply packet=%u node=%s role=%u new=%d path=zero-hop "
			      "local_rssi_dbm=%d local_snr_db=%d remote_snr_qdb=%d\n",
			      frame->packet.number, key, node.role, added, frame->packet.rssi_dbm, frame->packet.snr_db, remote_snr);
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
			      frame->packet.number, key, (long long)(frame->packet.received_ms - exchange.tx_ms),
			      reply.clock, reply.status, frame->packet.rssi_dbm, frame->packet.snr_db);
		evidence->kind = EVIDENCE_PING;
		evidence->path = ADVERT_ZERO_HOP;
		memcpy(evidence->key, exchange.probe.target, sizeof(evidence->key));
		if (exchange.tracked) {
			tracker.replies++;
			tracker.last_rssi = frame->packet.rssi_dbm;
			tracker.last_snr = frame->packet.snr_db;
			track_record(&tracker.position, &frame->packet);
			log_tracker_event(DIAG_EVENT_REPLY);
		}
		set_feedback("Ping reply");
		finish_exchange();
	}
}

static void process_advert(const struct received_frame *frame, struct evidence *evidence)
{
	struct meshcore_advert advert;

	if (!meshcore_decode_advert(frame->bytes, frame->length, &advert)) {
		rejected_adverts++;
		return;
	}
	discovery_record(&nodes, &advert);

	evidence->kind = EVIDENCE_SIGNED_ADVERT;
	evidence->path = advert.path;
	evidence->hops = advert.hops;
	memcpy(evidence->key, advert.key, sizeof(evidence->key));
}

static void process_frames(struct console_outputs outputs, unsigned int budget)
{
	struct received_frame frame;

	for (size_t i = 0; i < budget && k_msgq_get(&received_frames, &frame, K_NO_WAIT) == 0; ++i) {
		struct evidence evidence = {0};

		if (active_reply_candidate(frame.bytes, frame.length)) {
			process_active_reply(outputs, &frame, &evidence);
		} else if (frame.length != 0) {
			process_advert(&frame, &evidence);
		}
		if (storage_status == 0 && history_append(&frame.packet, &evidence) != 0) {
			storage_errors++;
		}
	}
}

static int64_t tx_cooldown_until(bool tracked)
{
	return exchange.tx_attempted ?
		exchange.last_tx_start_ms + (tracked ? TRACK_INTERVAL_MS : MANUAL_TX_COOLDOWN_MS) : 0;
}

static int64_t next_tx_allowed(bool tracked)
{
	k_spinlock_key_t lock = k_spin_lock(&status_lock);
	const int64_t quiet_until = survey.latest_packet.number == 0 ? 0 :
		survey.latest_packet.received_ms + 750;

	k_spin_unlock(&status_lock, lock);
	return MAX(tx_cooldown_until(tracked), quiet_until);
}

static void send_request(struct console_outputs outputs, const uint8_t *target, int *rx_result,
			 bool tracked)
{
	if (!tracked) {
		return_to_normal(target != NULL ? PAGE_STATUS : PAGE_NODES);
	}
	const int64_t now = k_uptime_get();

	if (*rx_result != 0 || exchange.kind != EXCHANGE_IDLE || now < next_tx_allowed(tracked)) {
		if (*rx_result != 0) {
			output_printf(outputs, "request blocked=radio-unavailable rx=%d\n", *rx_result);
			set_feedback("Radio error");
		} else if (now < tx_cooldown_until(tracked)) {
			const long long remaining = tx_cooldown_until(tracked) - now;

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
	if (!tracked && ui.panel_on && ble_console_passkey() < 0) {
		show_normal(*rx_result, outputs.ble_session != 0);
	}
	exchange.last_tx_start_ms = k_uptime_get();
	exchange.tx_attempted = true;
	int tx_result = lora_recv_async(radio, NULL, NULL);

	if (tx_result == 0) {
		tx_result = board_radio_tx_path(true);
	}
	if (tx_result == 0) {
		tx_result = lora_send(radio, frame, size);
	}
	exchange.tx_ms = k_uptime_get();
	*rx_result = board_radio_tx_path(false);
	if (*rx_result == 0) {
		*rx_result = lora_recv_async(radio, receive_frame, NULL);
	}
	if (tx_result == 0 && *rx_result == 0) {
		exchange.kind = target != NULL ? EXCHANGE_PING : EXCHANGE_DISCOVER;
		exchange.tracked = tracked;
		exchange.tag = tag;
		exchange.replies = 0;
		exchange.until_ms = exchange.tx_ms + (target != NULL ? 10000 : 25000);
		if (tracked) {
			exchange.until_ms = MIN(exchange.until_ms, tx_cooldown_until(true));
		}
		set_feedback(target != NULL ? "Ping waiting" : "Discovering");
		if (tracked) {
			tracker.sent++;
		}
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
	send_request(outputs, node->key, rx_result, false);
}

static int64_t next_tracker_ping(void)
{
	return MAX(tracker.next_ping_ms, next_tx_allowed(true));
}

static void start_tracker(struct console_outputs outputs, const struct meshcore_advert *node)
{
	char key[2 * MESHCORE_KEY_BYTES + 1];

	tracker.enabled = true;
	tracker.sent = 0;
	tracker.replies = 0;
	tracker.position = (struct track_position){0};
	tracker.next_ping_ms = k_uptime_get();
	memcpy(tracker.key, node->key, sizeof(tracker.key));
	snprintk(tracker.name, sizeof(tracker.name), "%s", node->name);
	bin2hex(tracker.key, sizeof(tracker.key), key, sizeof(key));
	output_printf(outputs, "tracker_start node=%s interval_ms=%u\n", key, TRACK_INTERVAL_MS);
	log_tracker_event(DIAG_EVENT_START);
	return_to_normal(PAGE_TRACKER);
}

static void stop_tracker(struct console_outputs outputs)
{
	if (tracker.enabled) {
		log_tracker_event(DIAG_EVENT_STOP);
		tracker.enabled = false;
		exchange.tracked = false;
		output_printf(outputs, "tracker_stop sent=%u replies=%u\n", tracker.sent, tracker.replies);
		set_feedback("Tracker stopped");
	}
}

static void service_tracker(struct console_outputs outputs, int *rx_result)
{
	if (!tracker.enabled || *rx_result != 0 || exchange.kind != EXCHANGE_IDLE ||
	    ((ui.page == PAGE_TRACKER || ui.page == PAGE_TRACK_MAP) && atomic_get(&button_held)) ||
	    k_uptime_get() < next_tracker_ping()) {
		return;
	}
	char key[2 * MESHCORE_KEY_BYTES + 1];

	tracker.next_ping_ms = k_uptime_get() + TRACK_INTERVAL_MS;
	bin2hex(tracker.key, sizeof(tracker.key), key, sizeof(key));
	output_printf(outputs, "ping_target node=%s via=tracker t_ms=%lld\n",
		      key, (long long)k_uptime_get());
	send_request(outputs, tracker.key, rx_result, true);
}

static struct survey_state survey_snapshot(void)
{
	k_spinlock_key_t lock = k_spin_lock(&status_lock);
	const struct survey_state status = survey;

	k_spin_unlock(&status_lock, lock);
	return status;
}

static bool read_cursor(const char *text, uint64_t *cursor)
{
	if (text[strspn(text, "0123456789")] != '\0') {
		return false;
	}
	errno = 0;
	*cursor = strtoull(text, NULL, 10);
	return errno == 0;
}

static void print_history_record(struct console_outputs outputs, const struct history_record *record)
{
	static const char *const kinds[] = {"rf", "signed-advert", "discovery", "ping"};
	const struct observation *packet = &record->packet;
	const struct evidence *evidence = &record->evidence;
	char key[MESHCORE_KEY_BYTES * 2 + 1] = "-";

	if (evidence->kind != EVIDENCE_RF) {
		bin2hex(evidence->key, sizeof(evidence->key), key, sizeof(key));
	}
	const char *kind = (unsigned int)evidence->kind < ARRAY_SIZE(kinds) ?
		kinds[evidence->kind] : "unknown";

	output_printf(outputs,
		      "history id=%llu boot=%llu packet=%u rx_ms=%lld bytes=%u rssi_dbm=%d "
		      "snr_db=%d tagged=%d evidence=%s node=%s path=%u hops=%u\n",
		      (unsigned long long)record->id, (unsigned long long)record->boot,
		      packet->number, (long long)packet->received_ms, packet->bytes,
		      packet->rssi_dbm, packet->snr_db, packet->tagged, kind, key,
		      evidence->path, evidence->hops);
	if (evidence->kind == EVIDENCE_DISCOVERY) {
		output_printf(outputs, "history_discovery id=%llu remote_snr_qdb=%d\n",
			      (unsigned long long)record->id, evidence->remote_snr_qdb);
	}
	if (packet->tagged) {
		const struct survey_fix *fix = &packet->fix;

		output_printf(outputs,
			      "history_fix id=%llu lat_ndeg=%lld lon_ndeg=%lld altitude_mm=%d "
			      "utc_date=%02u-%02u-%02u utc_ms=%u sats=%u hdop_x1000=%u "
			      "status=%u quality=%u fix_age_ms=%lld\n",
			      (unsigned long long)record->id, (long long)fix->latitude_ndeg,
			      (long long)fix->longitude_ndeg, fix->altitude_mm, fix->utc_year,
			      fix->utc_month, fix->utc_day, fix->utc_ms_of_day, fix->satellites,
			      fix->hdop_milli, fix->status, fix->quality,
			      (long long)(packet->received_ms - fix->acquired_ms));
	}
}

static void print_history(struct console_outputs outputs, uint64_t after)
{
	static struct history_record records[HISTORY_PAGE_SIZE];
	size_t count;
	int rc = history_read(after, records, &count);

	if (rc != 0) {
		output_printf(outputs, "history error=%d\n", rc);
		return;
	}
	for (size_t i = 0; i < count; ++i) {
		print_history_record(outputs, &records[i]);
	}
	output_printf(outputs, "history_end count=%u stored=%u after=%llu\n", (unsigned int)count,
		      (unsigned int)history_count(),
		      (unsigned long long)(count > 0 ? records[count - 1].id : after));
}

static void print_gnss_start(struct console_outputs outputs)
{
	output_printf(outputs, "gnss_start profile=zephcore-fixed-rail-dcdc receiver=uc6580 driver=gnss-nmea-generic rc=%d ready=%d\n",
		      gnss_start_status, device_is_ready(gps));
}

static void print_radio_profile(struct console_outputs outputs)
{
	output_printf(outputs,
		      "radio profile region=%s freq_hz=%u bw_khz=62.5 sf=8 cr=4/5 tx_dbm=%d\n",
		      CONFIG_MESH_FINDER_REGION_NAME, listen_config.frequency,
		      listen_config.tx_power);
}

static void print_firmware_version(struct console_outputs outputs)
{
	output_printf(outputs, "firmware version=%s stage=7\n", CONFIG_MESH_FINDER_FW_VERSION);
#if defined(CONFIG_BT)
	output_line(outputs, "warning Bluetooth is enabled; Bluetooth may affect GNSS acquisition on the T096\n");
#else
	output_line(outputs, "BLE console disabled; GNSS test build\n");
#endif
}

static bool course_available(const struct survey_fix *fix)
{
	/* A single-antenna GNSS course is a direction of travel. */
	return fix->speed_mm_s != UINT32_MAX && fix->speed_mm_s >= 600U &&
		fix->bearing_mdeg < 360000U;
}

struct track_navigation {
	struct track_point offset;
	float distance;
	int bearing;
	int relative;
	bool available;
	bool bearing_known;
	bool relative_known;
};

static bool track_estimate_current(const struct track_position *track)
{
	return track->status == TRACK_SOLVED && k_uptime_get() - track->last_sample_ms <= 300000;
}

static struct track_navigation tracker_navigation(const struct survey_fix *fix, bool fresh)
{
	const struct track_position *track = &tracker.position;
	struct track_navigation nav = {0};

	if (!fresh || !track_estimate_current(track)) {
		return nav;
	}
	const struct track_point own = track_project(track, fix);

	nav.available = true;
	nav.offset.east = track->estimate.east - own.east;
	nav.offset.north = track->estimate.north - own.north;
	nav.distance = hypotf(nav.offset.east, nav.offset.north);
	nav.bearing = ((int)lroundf(atan2f(nav.offset.east, nav.offset.north) * 57.2957795f) + 360) % 360;
	nav.bearing_known = nav.distance > fmaxf(5.0f, track->error_m);
	nav.relative_known = nav.bearing_known && course_available(fix);
	if (nav.relative_known) {
		nav.relative = (nav.bearing - (int)((fix->bearing_mdeg + 500U) / 1000U) + 540) % 360 - 180;
	}
	return nav;
}

static void print_tracker_position(struct console_outputs outputs)
{
	if (!tracker.enabled) {
		return;
	}
	const struct survey_state status = survey_snapshot();
	const bool fresh = survey_fix_state(&status, k_uptime_get()) == FIX_FRESH;
	const struct track_navigation nav = tracker_navigation(&status.latest_fix, fresh);
	const struct track_position *fit = &tracker.position;
	char key[2 * MESHCORE_KEY_BYTES + 1];

	bin2hex(tracker.key, sizeof(tracker.key), key, sizeof(key));
	output_printf(outputs, "track_fit node=%s status=%s samples=%u replies=%u\n",
		      key, fit->status == TRACK_SOLVED && !track_estimate_current(fit) ?
		      "stale" : track_fit_status_name(fit->status), fit->count, tracker.replies);
	if (track_estimate_current(fit)) {
		int64_t lat, lon;

		track_coordinates(fit, &lat, &lon);
		output_printf(outputs, "track_position lat_ndeg=%lld lon_ndeg=%lld spread_m=%d "
			      "exponent_x100=%d reference_dbm_x10=%d residual_db_x10=%d inliers=%u\n",
			      (long long)lat, (long long)lon, (int)ceilf(fit->error_m),
			      (int)lroundf(100 * fit->path_loss), (int)lroundf(10 * fit->reference_dbm),
			      (int)lroundf(10 * fit->residual_db), fit->inliers);
	}
	char packets[TRACK_SAMPLE_CAPACITY * 11 + 1];
	size_t written = 0;
	const unsigned int oldest = fit->count < TRACK_SAMPLE_CAPACITY ? 0 : fit->next;

	packets[0] = '\0';
	for (unsigned int i = 0; i < fit->count; i++) {
		const unsigned int index = (oldest + i) % TRACK_SAMPLE_CAPACITY;

		written += snprintk(packets + written, sizeof(packets) - written,
				     "%s%u", i == 0 ? "" : ",", fit->samples[index].packet);
	}
	output_printf(outputs, "track_samples packets=%s\n", packets);
	output_printf(outputs, "track_map fix=%d estimate=%d distance_m=%d bearing_deg=%d "
		      "relative_known=%d relative_deg=%d east_m=%d north_m=%d\n",
		      fresh, nav.available, nav.available ? (int)lroundf(nav.distance) : -1,
		      nav.bearing_known ? nav.bearing : -1, nav.relative_known, nav.relative,
		      (int)lroundf(nav.offset.east), (int)lroundf(nav.offset.north));
}

static size_t fill_diag_snapshot(struct diag_snapshot *snap, struct diag_satellite *diag_sats)
{
	static struct gnss_satellite rows[SATELLITE_CAPACITY];
	const int64_t now = k_uptime_get();
	const struct survey_state status = survey_snapshot();
	const struct survey_fix *fix = &status.latest_fix;
	struct satellite_summary sky;
	const enum fix_state state = survey_fix_state(&status, now);
	const bool fresh = state == FIX_FRESH;
	const size_t count = satellites_snapshot(diag_sats != NULL ? rows : NULL, &sky);
	const int battery_mv = board_battery_mv();

	memset(snap, 0, sizeof(*snap));
	snap->t_ms = now;
	snap->fix_state = (uint8_t)state;
	snap->fix = *fix;
	snap->cog_valid = fresh && course_available(fix);
	snap->updates = status.gnss_updates;
	snap->rx = status.latest_packet.number;
	snap->tagged = status.tagged_packets;
	snap->stored = (uint32_t)history_count();
	snap->used = fresh ? fix->satellites : 0;
	snap->visible = (uint16_t)sky.visible;
	snap->signal_rows = (uint16_t)count;
	snap->measured = (uint16_t)sky.measured_signals;
	snap->peak_cn0 = sky.peak_cn0;
	snap->boot_peak_cn0 = sky.boot_peak_cn0;
	snap->last_signal_age_ms = sky.boot_peak_cn0 ?
		(int32_t)(k_uptime_get_32() - sky.last_signal_ms) : -1;
	snap->ttff_ms = status.first_fix_ms ? status.first_fix_ms : -1;
	snap->fix_age_ms = fix->valid ? now - fix->acquired_ms : -1;
	snap->battery_mv = battery_mv > 0 ? (int16_t)battery_mv : -1;
	snap->nodes = (uint16_t)nodes.count;
	snap->storage_errors = storage_errors;
	snap->console_drops = (int32_t)atomic_get(&console_drops);
	snap->advert_drops = (int32_t)atomic_get(&advert_drops);
	snap->rejected_adverts = rejected_adverts;
	snap->ble_drops = (int32_t)ble_console_drops();
	snap->command_drops = (int32_t)ble_console_command_drops();
	snap->diag_errors = diag_errors;
	if (diag_sats != NULL) {
		for (size_t i = 0; i < count && i < DIAG_MAX_SATELLITES; i++) {
			const struct gnss_satellite *row = &rows[i];
			struct diag_satellite *dst = &diag_sats[i];

			dst->system = (uint16_t)row->system;
			dst->prn = row->prn;
			dst->snr = row->snr;
			dst->elevation = row->elevation;
			dst->azimuth = row->azimuth;
			dst->is_tracked = row->is_tracked;
			dst->is_corrected = row->is_corrected;
			dst->has_signal = satellite_has_signal(row) ? 1 : 0;
		}
	}
	if (tracker.enabled) {
		const struct track_position *p = &tracker.position;
		const struct track_navigation nav = tracker_navigation(fix, fresh);
		struct diag_tracker_snapshot *t = &snap->tracker;
		const unsigned int oldest = p->count < TRACK_SAMPLE_CAPACITY ? 0 : p->next;

		t->enabled = true;
		t->status = (uint8_t)p->status;
		t->count = (uint8_t)p->count;
		t->next = (uint8_t)p->next;
		t->inliers = (uint16_t)p->inliers;
		t->replies = tracker.replies;
		t->sent = tracker.sent;
		memcpy(t->key, tracker.key, sizeof(t->key));
		t->lat_ndeg = p->lat_ndeg;
		t->lon_ndeg = p->lon_ndeg;
		t->last_sample_ms = p->last_sample_ms;
		t->estimate_east = p->estimate.east;
		t->estimate_north = p->estimate.north;
		t->east_scale = p->east_scale;
		t->error_m = p->error_m;
		t->path_loss = p->path_loss;
		t->reference_dbm = p->reference_dbm;
		t->residual_db = p->residual_db;
		t->map_fix = fresh;
		t->map_estimate = nav.available;
		t->map_relative_known = nav.relative_known;
		t->map_distance = nav.available ? (int32_t)lroundf(nav.distance) : -1;
		t->map_bearing = nav.bearing_known ? nav.bearing : -1;
		t->map_relative = nav.relative;
		t->map_east = nav.available ? (int32_t)lroundf(nav.offset.east) : 0;
		t->map_north = nav.available ? (int32_t)lroundf(nav.offset.north) : 0;
		t->sample_count = p->count;
		for (unsigned int i = 0; i < p->count; i++) {
			const unsigned int index = (oldest + i) % TRACK_SAMPLE_CAPACITY;

			t->samples[i] = p->samples[index].packet;
		}
	}
	return count;
}

static void log_tracker_event(uint8_t event)
{
	if (diag_storage_status != 0 || data_export_active()) {
		return;
	}
	static struct diag_snapshot snap;

	fill_diag_snapshot(&snap, NULL);
	const int rc = diag_log_append_tracker(&snap, event);

	if (rc != 0) {
		diag_errors++;
	}
}

static void log_periodic_snapshot(void)
{
	if (diag_storage_status != 0 || data_export_active()) {
		return;
	}
	static struct diag_snapshot snap;
	static struct diag_satellite sats[DIAG_MAX_SATELLITES];
	const size_t count = fill_diag_snapshot(&snap, sats);
	const int rc = diag_log_append_periodic(&snap, sats,
						MIN(count, (size_t)DIAG_MAX_SATELLITES));

	if (rc != 0) {
		diag_errors++;
	}
}

static void print_gps(struct console_outputs outputs)
{
	const struct survey_state status = survey_snapshot();
	const struct survey_fix *fix = &status.latest_fix;
	const int64_t now = k_uptime_get();
	struct satellite_summary sky;
	const size_t signals = satellites_snapshot(NULL, &sky);
	const bool fresh = survey_fix_state(&status, now) == FIX_FRESH;

	print_gnss_start(outputs);
	output_printf(outputs,
		      "gps state=%s status=%u quality=%u updates=%u used=%u visible=%u signal_rows=%u "
		      "hdop_x1000=%u ttff_ms=%lld fix_age_ms=%lld rx=%u tagged=%u stored=%u\n",
		      gps_status(&status, now), fix->status, fix->quality, status.gnss_updates,
		      fresh ? fix->satellites : 0U, (unsigned int)sky.visible, (unsigned int)signals,
		      fresh ? fix->hdop_milli : 0U,
		      (long long)(status.first_fix_ms ? status.first_fix_ms : -1),
		      (long long)(fix->valid ? now - fix->acquired_ms : -1),
		      status.latest_packet.number, status.tagged_packets, (unsigned int)history_count());
	output_printf(outputs, "gnss_signal measured=%u peak_cn0_db_hz=%d boot_peak_cn0_db_hz=%d "
		      "last_signal_age_ms=%d\n",
		      (unsigned int)sky.measured_signals, sky.measured_signals ? sky.peak_cn0 : -1,
		      sky.boot_peak_cn0 ? sky.boot_peak_cn0 : -1,
		      sky.boot_peak_cn0 ? (int)(k_uptime_get_32() - sky.last_signal_ms) : -1);
	if (fresh) {
		output_printf(outputs,
			      "gps_position lat_ndeg=%lld lon_ndeg=%lld altitude_mm=%d geoid_mm=%d "
			      "speed_mm_s=%d bearing_mdeg=%d cog_valid=%d utc_date=%02u-%02u-%02u utc_ms=%u rmc_fields=%d\n",
			      (long long)fix->latitude_ndeg, (long long)fix->longitude_ndeg,
			      fix->altitude_mm, fix->geoid_mm,
			      fix->speed_mm_s == UINT32_MAX ? -1 : (int)fix->speed_mm_s,
			      fix->bearing_mdeg == UINT32_MAX ? -1 : (int)fix->bearing_mdeg,
			      course_available(fix), fix->utc_year, fix->utc_month, fix->utc_day, fix->utc_ms_of_day,
			      fix->utc_day != 0);
	}
}

static void print_satellite_row(struct console_outputs outputs, const struct gnss_satellite *sat,
				size_t i)
{
	char cn0[4] = "NA";

	if (satellite_has_signal(sat)) {
		snprintk(cn0, sizeof(cn0), "%u", sat->snr);
	}
	output_printf(outputs,
		      "satellite index=%u system=%s prn=%u cn0_db_hz=%s "
		      "elevation_deg=%u azimuth_deg=%u tracked=%d\n",
		      (unsigned int)i, satellite_system(sat->system), sat->prn, cn0,
		      sat->elevation, sat->azimuth, satellite_has_signal(sat));
}

static void print_satellites(struct console_outputs outputs, size_t offset)
{
	struct gnss_satellite visible[SATELLITE_CAPACITY];
	struct satellite_summary sky;
	const size_t count = satellites_snapshot(visible, &sky);
	const size_t end = MIN(offset + HISTORY_PAGE_SIZE, count);

	for (size_t i = offset; i < end; ++i) {
		print_satellite_row(outputs, &visible[i], i);
	}
	output_printf(outputs, "satellites_end visible=%u signal_rows=%u next=%u\n",
		      (unsigned int)sky.visible, (unsigned int)count, (unsigned int)end);
}

static const char *diag_fix_state_name(uint8_t state)
{
	switch (state) {
	case FIX_FRESH:
		return "fix";
	case FIX_STALE:
		return "stale";
	case FIX_UNAVAILABLE:
		return "no-fix";
	case FIX_WAITING:
		return "waiting";
	default:
		return "unknown";
	}
}

static const char *diag_kind_name(uint8_t kind)
{
	switch (kind) {
	case DIAG_RECORD_PERIODIC:
		return "periodic";
	case DIAG_RECORD_TRACKER:
		return "tracker";
	default:
		return "unknown";
	}
}

static const char *diag_event_name(uint8_t event)
{
	switch (event) {
	case DIAG_EVENT_NONE:
		return "none";
	case DIAG_EVENT_START:
		return "start";
	case DIAG_EVENT_STOP:
		return "stop";
	case DIAG_EVENT_REPLY:
		return "reply";
	default:
		return "unknown";
	}
}

static void print_diag_entry(struct console_outputs outputs,
			     const struct diag_record_view *entry)
{
	const struct diag_snapshot *s = &entry->snapshot;
	const struct diag_tracker_snapshot *t = &s->tracker;
	const unsigned long long id = entry->id;
	const unsigned long long boot = entry->boot;
	const long long t_ms = (long long)s->t_ms;
	const char *kind = diag_kind_name(entry->kind);
	const char *event = diag_event_name(entry->event);
	const int peak = s->measured != 0 ? (int)s->peak_cn0 : -1;
	const int boot_peak = s->boot_peak_cn0 != 0 ? (int)s->boot_peak_cn0 : -1;

	output_printf(outputs,
		      "diag_gnss id=%llu boot=%llu kind=%s event=%s t_ms=%lld state=%s "
		      "fix_valid=%d status=%u quality=%u cog_valid=%d updates=%u rx=%u tagged=%u "
		      "stored=%u used=%u visible=%u signal_rows=%u measured=%u\n",
		      id, boot, kind, event, t_ms, diag_fix_state_name(s->fix_state),
		      s->fix.valid ? 1 : 0, s->fix.status, s->fix.quality, s->cog_valid ? 1 : 0,
		      s->updates, s->rx, s->tagged, s->stored, s->used, s->visible,
		      s->signal_rows, s->measured);
	output_printf(outputs,
		      "diag_signal id=%llu boot=%llu t_ms=%lld peak_cn0_db_hz=%d "
		      "boot_peak_cn0_db_hz=%d last_signal_age_ms=%d hdop_x1000=%u "
		      "ttff_ms=%lld fix_age_ms=%lld battery_mv=%d\n",
		      id, boot, t_ms, peak, boot_peak, s->last_signal_age_ms,
		      s->fix.hdop_milli, (long long)s->ttff_ms, (long long)s->fix_age_ms,
		      (int)s->battery_mv);
	output_printf(outputs,
		      "diag_counters id=%llu boot=%llu t_ms=%lld nodes=%u storage_errors=%u "
		      "console_drops=%ld advert_drops=%ld rejected_adverts=%u ble_drops=%ld "
		      "command_drops=%ld diag_errors=%u\n",
		      id, boot, t_ms, s->nodes, s->storage_errors,
		      (long)s->console_drops, (long)s->advert_drops, s->rejected_adverts,
		      (long)s->ble_drops, (long)s->command_drops, s->diag_errors);
	if (s->fix.valid) {
		output_printf(outputs,
			      "diag_position id=%llu boot=%llu t_ms=%lld lat_ndeg=%lld "
			      "lon_ndeg=%lld altitude_mm=%d geoid_mm=%d speed_mm_s=%d "
			      "bearing_mdeg=%d cog_valid=%d utc_date=%02u-%02u-%02u "
			      "utc_ms=%u rmc_fields=%d\n",
			      id, boot, t_ms, (long long)s->fix.latitude_ndeg,
			      (long long)s->fix.longitude_ndeg, s->fix.altitude_mm,
			      s->fix.geoid_mm,
			      s->fix.speed_mm_s == UINT32_MAX ? -1 : (int)s->fix.speed_mm_s,
			      s->fix.bearing_mdeg == UINT32_MAX ? -1 : (int)s->fix.bearing_mdeg,
			      s->cog_valid ? 1 : 0, s->fix.utc_year, s->fix.utc_month,
			      s->fix.utc_day, s->fix.utc_ms_of_day, s->fix.utc_day != 0 ? 1 : 0);
	}
	if (entry->kind == DIAG_RECORD_TRACKER) {
		char key[2 * MESHCORE_KEY_BYTES + 1];

		bin2hex(t->key, sizeof(t->key), key, sizeof(key));
		output_printf(outputs,
			      "diag_track_event id=%llu boot=%llu t_ms=%lld event=%s node=%s\n",
			      id, boot, t_ms, event, key);
	}
	if (entry->kind == DIAG_RECORD_TRACKER || t->enabled) {
		const bool solved = t->status == TRACK_SOLVED &&
			s->t_ms >= t->last_sample_ms && s->t_ms - t->last_sample_ms <= 300000;
		const char *status = t->status == TRACK_SOLVED && !solved ?
			"stale" : (t->status <= TRACK_SOLVED ?
			track_fit_status_name((enum track_fit_status)t->status) : "unknown");

		output_printf(outputs,
			      "diag_track_fit id=%llu boot=%llu t_ms=%lld enabled=%d status=%s "
			      "samples=%u next=%u replies=%u sent=%u inliers=%u\n",
			      id, boot, t_ms, t->enabled ? 1 : 0, status, t->count,
			      t->next, t->replies, t->sent, t->inliers);
		if (solved) {
			struct track_position position = {
				.lat_ndeg = t->lat_ndeg,
				.lon_ndeg = t->lon_ndeg,
				.estimate = {.east = t->estimate_east, .north = t->estimate_north},
				.east_scale = t->east_scale,
			};
			int64_t lat, lon;

			track_coordinates(&position, &lat, &lon);
			output_printf(outputs,
				      "diag_track_position id=%llu boot=%llu t_ms=%lld lat_ndeg=%lld "
				      "lon_ndeg=%lld spread_m=%d exponent_x100=%d reference_dbm_x10=%d "
				      "residual_db_x10=%d inliers=%u\n",
				      id, boot, t_ms, (long long)lat, (long long)lon,
				      (int)ceilf(t->error_m), (int)lroundf(100 * t->path_loss),
				      (int)lroundf(10 * t->reference_dbm),
				      (int)lroundf(10 * t->residual_db), t->inliers);
		}
		output_printf(outputs,
			      "diag_track_map id=%llu boot=%llu t_ms=%lld fix=%d estimate=%d "
			      "distance_m=%d bearing_deg=%d relative_known=%d relative_deg=%d "
			      "east_m=%d north_m=%d\n",
			      id, boot, t_ms, t->map_fix ? 1 : 0, t->map_estimate ? 1 : 0,
			      t->map_distance, t->map_bearing, t->map_relative_known ? 1 : 0,
			      t->map_relative, t->map_east, t->map_north);
	}
	if (entry->kind == DIAG_RECORD_TRACKER && t->sample_count > 0) {
		for (size_t first = 0; first < t->sample_count; first += 8) {
			const size_t end = MIN(first + 8, t->sample_count);
			char packets[128];
			size_t written = 0;

			packets[0] = '\0';
			for (size_t i = first; i < end; i++) {
				written += snprintk(packets + written, sizeof(packets) - written,
						     "%s%u", i == first ? "" : ",", t->samples[i]);
			}
			output_printf(outputs,
				      "diag_track_samples id=%llu boot=%llu t_ms=%lld first=%u "
				      "count=%u packets=%s\n",
				      id, boot, t_ms, (unsigned int)first,
				      (unsigned int)t->sample_count, packets);
		}
	}
	if (entry->kind == DIAG_RECORD_PERIODIC) {
		if (entry->satellite_count == 0) {
			output_printf(outputs,
				      "diag_satellites id=%llu boot=%llu t_ms=%lld first=0 total=0 rows=\n",
				      id, boot, t_ms);
		}
		for (size_t first = 0; first < entry->satellite_count; first += 7) {
			const size_t end = MIN(first + 7, (size_t)entry->satellite_count);
			char rows[256];
			size_t written = 0;

			rows[0] = '\0';
			for (size_t i = first; i < end; i++) {
				const struct diag_satellite *sat = &entry->satellites[i];
				char cn0[4] = "NA";

				if (sat->has_signal) {
					snprintk(cn0, sizeof(cn0), "%u", sat->snr);
				}
				written += snprintk(rows + written, sizeof(rows) - written,
						    "%s%s:%u:%s:%u:%u:%u:%u:%u",
						    i == first ? "" : ",",
						    satellite_system((enum gnss_system)sat->system),
						    sat->prn, cn0, sat->elevation, sat->azimuth,
						    sat->has_signal, sat->is_tracked, sat->is_corrected);
			}
			output_printf(outputs,
				      "diag_satellites id=%llu boot=%llu t_ms=%lld first=%u "
				      "total=%u rows=%s\n",
				      id, boot, t_ms, (unsigned int)first,
				      (unsigned int)entry->satellite_count, rows);
		}
	}
}

static void print_node_row(struct console_outputs outputs, const struct meshcore_advert *node)
{
	char key[MESHCORE_KEY_BYTES * 2 + 1];

	bin2hex(node->key, sizeof(node->key), key, sizeof(key));
	output_printf(outputs, "node=%s name=\"%s\" role=%u signed_advert=%d\n",
		      key, node->name, node->role, node->signed_advert);
}

static struct {
	struct console_outputs outputs;
	struct discovery nodes;
	struct gnss_satellite satellites[SATELLITE_CAPACITY];
	struct history_record page[HISTORY_PAGE_SIZE];
	struct diag_record_view diag_page[DIAG_PAGE_SIZE];
	size_t satellite_count, satellite_index, node_index;
	size_t page_count, page_index, records, expected;
	size_t diag_page_count, diag_page_index, diag_records;
	uint64_t end_id, cursor;
	uint64_t diag_end_id, diag_cursor;
	int64_t next_ms;
	long ble_drops;
	bool active, started, diag_only;
} data_export;

static bool data_export_active(void)
{
	return data_export.active;
}

static void start_data_export(struct console_outputs outputs)
{
	if (data_export.active) {
		output_line(outputs, "data error=busy\n");
		return;
	}
	memset(&data_export, 0, sizeof(data_export));
	data_export.outputs = outputs;
	data_export.nodes = nodes;
	data_export.satellite_count = satellites_snapshot(data_export.satellites, NULL);
	if (storage_status == 0) {
		data_export.expected = history_count();
		data_export.end_id = history_last_id();
	}
	data_export.ble_drops = ble_console_drops();
	data_export.active = true;
}

static void start_diag_export(struct console_outputs outputs, uint64_t after)
{
	if (data_export.active) {
		output_line(outputs, "diag error=busy\n");
		return;
	}
	if (diag_storage_status != 0) {
		output_printf(outputs, "diag error=unavailable rc=%d\n", diag_storage_status);
		return;
	}
	memset(&data_export, 0, sizeof(data_export));
	data_export.outputs = outputs;
	data_export.diag_only = true;
	data_export.diag_cursor = after;
	data_export.diag_end_id = diag_log_last_id();
	data_export.ble_drops = ble_console_drops();
	data_export.active = true;
}

static void finish_data_export(const char *status, int rc)
{
	output_printf(data_export.outputs,
		      "data_end status=%s records=%u expected=%u rc=%d\n",
		      status, (unsigned int)data_export.records, (unsigned int)data_export.expected, rc);
	data_export.active = false;
}

static void finish_diag_export(const char *status, int rc)
{
	output_printf(data_export.outputs,
		      "diag_end status=%s records=%u after=%llu stored=%u rc=%d\n",
		      status, (unsigned int)data_export.diag_records,
		      (unsigned long long)data_export.diag_cursor,
		      (unsigned int)diag_log_count(), rc);
	data_export.active = false;
}

static void service_data_export(struct console_outputs connected)
{
	if (!data_export.active) {
		return;
	}
	const struct console_outputs outputs = data_export.outputs;
	const int64_t now = k_uptime_get();

	if ((outputs.usb && !connected.usb) ||
	    (outputs.ble_session != 0 && outputs.ble_session != connected.ble_session)) {
		data_export.active = false;
		return;
	}
	if (now < data_export.next_ms || (outputs.ble_session != 0 && !ble_console_has_room(28))) {
		return;
	}
	/* Leave time for the transport to drain and the main loop to store new packets. */
	data_export.next_ms = now + (outputs.ble_session != 0 ? 100 : 10);
	if (!data_export.started) {
		data_export.started = true;
		if (data_export.diag_only) {
			output_printf(outputs,
				      "diag_begin after=%llu stored=%u last_id=%llu init=%d errors=%u\n",
				      (unsigned long long)data_export.diag_cursor,
				      (unsigned int)diag_log_count(),
				      (unsigned long long)diag_log_last_id(), diag_storage_status,
				      diag_errors);
			return;
		}
		output_printf(outputs, "data_begin records=%u through=%llu satellites=%u nodes=%u\n",
			      (unsigned int)data_export.expected, (unsigned long long)data_export.end_id,
			      (unsigned int)data_export.satellite_count,
			      (unsigned int)data_export.nodes.count);
		print_firmware_version(outputs);
		print_radio_profile(outputs);
		print_gps(outputs);
		print_tracker_position(outputs);
		output_printf(outputs, "diag_log init=%d records=%u last_id=%llu errors=%u\n",
			      diag_storage_status, (unsigned int)diag_log_count(),
			      (unsigned long long)diag_log_last_id(), diag_errors);
		const int battery_mv = board_battery_mv();

		if (battery_mv > 0) {
			output_printf(outputs, "battery_mv=%d\n", battery_mv);
		} else {
			output_line(outputs, "battery unavailable\n");
		}
		output_printf(outputs, "storage init=%d records=%u errors=%u\n",
			      storage_status, (unsigned int)data_export.expected, storage_errors);
		return;
	}
	if (data_export.diag_only) {
		if (data_export.diag_cursor < data_export.diag_end_id) {
			if (data_export.diag_page_index == data_export.diag_page_count) {
				const int rc = diag_log_read(data_export.diag_cursor,
							     data_export.diag_page,
							     &data_export.diag_page_count);

				if (rc != 0) {
					finish_diag_export("read-error", rc);
					return;
				}
				data_export.diag_page_index = 0;
			}
			if (data_export.diag_page_count > 0) {
				const struct diag_record_view *entry =
					&data_export.diag_page[data_export.diag_page_index];

				if (entry->id <= data_export.diag_end_id) {
					print_diag_entry(outputs, entry);
					data_export.diag_cursor = entry->id;
					data_export.diag_page_index++;
					data_export.diag_records++;
					return;
				}
			}
		}
		finish_diag_export("ok", 0);
		return;
	}
	if (data_export.satellite_index < data_export.satellite_count) {
		const size_t i = data_export.satellite_index++;

		print_satellite_row(outputs, &data_export.satellites[i], i);
		return;
	}
	if (data_export.node_index < data_export.nodes.count) {
		print_node_row(outputs, &data_export.nodes.recent[data_export.node_index++]);
		return;
	}
	if (data_export.cursor < data_export.end_id) {
		if (data_export.page_index == data_export.page_count) {
			const int rc = history_read(data_export.cursor, data_export.page,
						    &data_export.page_count);

			if (rc != 0) {
				finish_data_export("read-error", rc);
				return;
			}
			data_export.page_index = 0;
		}
		const struct history_record *record = &data_export.page[data_export.page_index];

		if (data_export.page_count > 0 && record->id <= data_export.end_id) {
			print_history_record(outputs, record);
			data_export.cursor = record->id;
			data_export.page_index++;
			data_export.records++;
			return;
		}
	}
	if (outputs.ble_session != 0 && !ble_console_idle()) {
		return;
	}
	const bool complete = data_export.records == data_export.expected &&
		(outputs.ble_session == 0 || data_export.ble_drops == ble_console_drops());

	if (storage_status != 0) {
		finish_data_export("storage-unavailable", storage_status);
	} else {
		finish_data_export(complete ? "ok" : "incomplete", 0);
	}
}

static void process_command(struct console_outputs outputs, char *text, int *rx_result, bool read_only)
{
	const char *argument = command_split(&text);

	if (*text == '\0') {
		return;
	}
	if (read_only && strcmp(text, "data") != 0 && strcmp(text, "history") != 0 &&
	    strcmp(text, "diag") != 0 && strcmp(text, "clean") != 0 &&
	    strcmp(text, "gps") != 0 && strcmp(text, "gnss") != 0 &&
	    strcmp(text, "satellites") != 0 && strcmp(text, "nodes") != 0) {
		output_line(outputs,
			    "USB commands: data, history [after_id], diag [after_id], clean, gps, gnss, "
			    "satellites [offset], nodes\n");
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
	} else if (strcmp(text, "history") == 0 || strcmp(text, "satellites") == 0) {
		uint64_t cursor;
		const bool is_history = strcmp(text, "history") == 0;

		if (!read_cursor(argument, &cursor) || (!is_history && cursor > SATELLITE_CAPACITY)) {
			output_printf(outputs, "%s error=invalid-cursor\n", text);
		} else if (is_history) {
			print_history(outputs, cursor);
		} else {
			print_satellites(outputs, (size_t)cursor);
		}
	} else if (strcmp(text, "diag") == 0) {
		uint64_t cursor;

		if (!read_cursor(argument, &cursor)) {
			output_line(outputs, "diag error=invalid-cursor\n");
		} else {
			start_diag_export(outputs, cursor);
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
			if (in_target_picker()) {
				reset_menu_timer(k_uptime_get());
			}
		}
		output_printf(outputs, "menu_timeout_s=%u\n", ui.menu_timeout_s);
	} else if (*argument != '\0') {
		output_line(outputs, "command error=unexpected-argument\n");
	} else if (strcmp(text, "discover") == 0) {
		send_request(outputs, NULL, rx_result, false);
	} else if (strcmp(text, "gps") == 0 || strcmp(text, "gnss") == 0) {
		print_gps(outputs);
	} else if (strcmp(text, "data") == 0) {
		start_data_export(outputs);
	} else if (strcmp(text, "clean") == 0) {
		if (data_export.active) {
			output_line(outputs, "clean error=busy\n");
		} else {
			const int history_rc = history_clear();
			const int diag_rc = diag_log_clear();

			storage_status = history_rc;
			diag_storage_status = diag_rc;
			if (history_rc == 0) {
				storage_errors = 0;
			}
			if (diag_rc == 0) {
				diag_errors = 0;
			}
			output_printf(outputs, "clean history_rc=%d diag_rc=%d\n", history_rc, diag_rc);
		}
	} else if (strcmp(text, "nodes") == 0) {
		output_printf(outputs, "nodes count=%u\n", (unsigned int)nodes.count);
		for (size_t i = 0; i < nodes.count; ++i) {
			print_node_row(outputs, &nodes.recent[i]);
		}
	} else if (strcmp(text, "sleep") == 0) {
		sleep_requested = true;
	} else if (strcmp(text, "tracker-stop") == 0) {
		stop_tracker(outputs);
		if (ui.page == PAGE_TRACKER || ui.page == PAGE_TRACK_MAP) {
			return_to_normal(PAGE_STATUS);
		}
	} else {
		output_line(outputs,
			    "commands: discover, nodes, ping <key or name>, sleep, menu-timeout [seconds], "
			    "gps, gnss, satellites [offset], history [after_id], data, diag [after_id], "
			    "clean, tracker-stop\n");
	}
}

static const struct meshcore_advert *repeater_at(size_t index)
{
	if (index < ui.target_count) {
		for (size_t i = 0; i < nodes.count; ++i) {
			const struct meshcore_advert *node = &nodes.recent[i];

			if (node->role == ACTIVE_ROLE_REPEATER &&
			    memcmp(node->key, ui.target_keys[index], sizeof(node->key)) == 0) {
				return node;
			}
		}
	}
	return NULL;
}

static void open_repeaters(bool track)
{
	ui.track_selection = track;
	ui.target_count = 0;
	ui.target_index = 0;
	for (size_t i = 0; i < nodes.count; ++i) {
		const struct meshcore_advert *node = &nodes.recent[i];

		if (node->role == ACTIVE_ROLE_REPEATER) {
			memcpy(ui.target_keys[ui.target_count++], node->key, sizeof(node->key));
		}
	}
	ui.page = PAGE_REPEATERS;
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
		case PAGE_PACKETS:
			return_to_normal(PAGE_GPS);
			break;
		case PAGE_GPS:
		case PAGE_POSITION:
		case PAGE_MOTION:
			ui.satellite_index = 0;
			return_to_normal(PAGE_SATELLITES);
			break;
		case PAGE_SATELLITES:
			return_to_normal(PAGE_DISCOVER);
			break;
		case PAGE_DISCOVER:
			return_to_normal(PAGE_PING);
			break;
		case PAGE_PING:
			return_to_normal(PAGE_TRACK);
			break;
		case PAGE_TRACK:
			return_to_normal(tracker.enabled ? PAGE_TRACKER : PAGE_SLEEP);
			break;
		case PAGE_TRACKER:
			return_to_normal(PAGE_TRACK_MAP);
			break;
		case PAGE_TRACK_MAP:
			return_to_normal(PAGE_SLEEP);
			break;
		case PAGE_SLEEP:
			return_to_normal(PAGE_NODES);
			break;
		case PAGE_REPEATERS:
			ui.target_index = (ui.target_index + 1U) % (ui.target_count + 1U);
			break;
		case PAGE_CONFIRM:
			ui.page = PAGE_REPEATERS;
			break;
		}
		return;
	}
	switch (ui.page) {
	case PAGE_DISCOVER:
		output_line(outputs, "discover_start via=button\n");
		send_request(outputs, NULL, rx_result, false);
		break;
	case PAGE_PING:
		open_repeaters(false);
		break;
	case PAGE_TRACK:
		if (tracker.enabled) {
			return_to_normal(PAGE_TRACKER);
		} else {
			open_repeaters(true);
		}
		break;
	case PAGE_SLEEP:
		return_to_normal(PAGE_STATUS);
		sleep_requested = true;
		break;
	case PAGE_REPEATERS:
		if (ui.target_index == ui.target_count) {
			return_to_normal(ui.normal_page);
		} else if (repeater_at(ui.target_index) != NULL) {
			ui.page = PAGE_CONFIRM;
		}
		break;
	case PAGE_CONFIRM: {
		const struct meshcore_advert *node = repeater_at(ui.target_index);

		if (node != NULL) {
			if (ui.track_selection) {
				start_tracker(outputs, node);
			} else {
				start_ping(outputs, node, "button", rx_result);
			}
		} else {
			ui.page = PAGE_REPEATERS;
			set_feedback("Node expired");
			output_line(outputs, "ping error=unknown-node via=button\n");
		}
		break;
	}
	case PAGE_TRACKER:
	case PAGE_TRACK_MAP:
		stop_tracker(outputs);
		return_to_normal(PAGE_STATUS);
		break;
	case PAGE_GPS:
		return_to_normal(PAGE_POSITION);
		break;
	case PAGE_POSITION:
		return_to_normal(PAGE_MOTION);
		break;
	case PAGE_MOTION:
		return_to_normal(PAGE_GPS);
		break;
	case PAGE_STATUS:
		return_to_normal(PAGE_PACKETS);
		break;
	case PAGE_PACKETS:
		return_to_normal(PAGE_STATUS);
		break;
	case PAGE_NODES:
		break;
	case PAGE_SATELLITES:
		ui.satellite_index++;
		break;
	}
}

static const char *gps_status(const struct survey_state *status, int64_t now_ms)
{
	if (gnss_start_status != 0 || !device_is_ready(gps)) {
		return "offline";
	}

	switch (survey_fix_state(status, now_ms)) {
	case FIX_FRESH:
		return "fix";
	case FIX_STALE:
		return "stale";
	case FIX_UNAVAILABLE:
		return now_ms - status->latest_fix.acquired_ms > 2500 ? "no-data" : "no-fix";
	default:
		return "waiting";
	}
}

static int init_screen(void)
{
	if (!device_is_ready(screen) || !gpio_is_ready_dt(&backlight)) {
		return -ENODEV;
	}

	int rc = gpio_pin_configure_dt(&backlight, GPIO_OUTPUT_ACTIVE);

	if (rc == 0) {
		rc = field_display_init(screen);
	}
	return rc == 0 ? display_blanking_off(screen) : rc;
}

static void draw_battery(void)
{
	const int mv = board_battery_mv();
	char label[13] = "--.--";

	if (mv > 0) {
		const unsigned int centivolts = DIV_ROUND_CLOSEST(mv, 10);

		snprintk(label, sizeof(label), "%u.%02uV", centivolts / 100, centivolts % 100);
	}
	field_fill(117, 0, 43, 16, FIELD_BAR);
	field_text(119, 2, label, mv > 0 ? FIELD_TEXT : FIELD_MUTED, true);
}

static int render_lines(const char *const *lines, size_t count)
{
	field_fill(0, 0, FIELD_WIDTH, FIELD_HEIGHT, FIELD_BG);
	field_fill(0, 0, FIELD_WIDTH, 16, FIELD_BAR);
	field_fill(0, 0, 2, 16, FIELD_ACCENT);
	for (size_t i = 0; i < count; ++i) {
		const char *line = lines[i];
		uint16_t color = i == 0 ? FIELD_ACCENT : FIELD_TEXT;

		if (strncmp(line, "TX ", 3) == 0 || strstr(line, "no-fix") != NULL ||
		    strstr(line, "error") != NULL || strstr(line, "timeout") != NULL) {
			color = FIELD_AMBER;
		} else if (strcmp(line, "Ping reply") == 0 || strcmp(line, "Discovery done") == 0) {
			color = FIELD_GREEN;
		}
		field_text(4, i * 16 + 2, line, color, true);
	}
	draw_battery();
	if (atomic_get(&button_held) && ble_console_passkey() < 0) {
		const char *ready = "Release to stay";

		switch (ui.page) {
		case PAGE_STATUS:
			ready = "Release for packets";
			break;
		case PAGE_PACKETS:
			ready = "Release for status";
			break;
		case PAGE_GPS:
			ready = "Release for coords";
			break;
		case PAGE_POSITION:
			ready = "Release for motion";
			break;
		case PAGE_MOTION:
			ready = "Release for GPS";
			break;
		default:
			break;
		}
		draw_hold_footer("", ready);
	}
	return field_present(screen);
}

static int64_t visible_cooldown(int64_t now)
{
	const bool tracked = ui.track_selection &&
		(ui.page == PAGE_REPEATERS || ui.page == PAGE_CONFIRM);

	return tx_cooldown_until(tracked) - now;
}

static void format_cooldown(char line[17], int64_t now)
{
	const int64_t remaining = visible_cooldown(now);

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
	char signal_line[20] = "Hold for packets";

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
	snprintk(header, sizeof(header), "Mesh-Finder%s",
		 storage_status != 0 || storage_errors != 0 || diag_storage_status != 0 ||
		 diag_errors != 0 ? " ST" : (ble_streaming ? " BT" : ""));
	const char *lines[] = {header, radio_line, gps_line, count_line, signal_line};

	return render_normal_lines(lines);
}

static int show_gps(const struct survey_state *status, const char *gnss)
{
	const struct survey_fix *fix = &status->latest_fix;
	struct satellite_summary sky;
	char state[19], signal[19], time[19];

	satellites_snapshot(NULL, &sky);
	if (strcmp(gnss, "fix") == 0) {
		snprintk(state, sizeof(state), "Fix / %u used", fix->satellites);
	} else {
		snprintk(state, sizeof(state), "GPS %s", gnss);
	}
	if (sky.measured_signals) {
		snprintk(signal, sizeof(signal), "Peak %u dB-Hz", sky.peak_cn0);
	} else {
		snprintk(signal, sizeof(signal), "No signals");
	}
	if (status->first_fix_ms != 0) {
		snprintk(time, sizeof(time), "First fix %u s", (unsigned int)(status->first_fix_ms / 1000));
	} else {
		snprintk(time, sizeof(time), "In view %u", (unsigned int)sky.visible);
	}
	const char *const lines[] = {"GPS", state, signal, time, "Hold for coords"};

	return render_lines(lines, ARRAY_SIZE(lines));
}

static void format_coordinate(char line[17], const char *label, int64_t value)
{
	const uint32_t degrees = (uint32_t)(llabs(value) / 1000000000);
	const uint32_t fraction = (uint32_t)(llabs(value) % 1000000000 / 1000);

	snprintk(line, 17, "%s%s%u.%06u", label, value < 0 ? "-" : "", degrees, fraction);
}

static int show_position(const struct survey_fix *fix, const char *gnss)
{
	char lat[17], lon[17], altitude[17];
	const char *const lines[] = {"GPS position", lat, lon, altitude, "Hold for motion"};

	if (strcmp(gnss, "fix") != 0) {
		const char *const no_fix[] = {"GPS position", gnss, "", "", "Hold for motion"};

		return render_lines(no_fix, ARRAY_SIZE(no_fix));
	}
	format_coordinate(lat, "Lat ", fix->latitude_ndeg);
	format_coordinate(lon, "Lon ", fix->longitude_ndeg);
	snprintk(altitude, sizeof(altitude), "Alt %d m", fix->altitude_mm / 1000);
	return render_lines(lines, ARRAY_SIZE(lines));
}

static int show_motion(const struct survey_fix *fix, const char *gnss)
{
	char speed[21], course[17];
	const char *const lines[] = {"GPS motion", speed, course, "", "Hold for GPS"};

	if (strcmp(gnss, "fix") != 0) {
		const char *const no_fix[] = {"GPS motion", gnss, "", "", "Hold for GPS"};

		return render_lines(no_fix, ARRAY_SIZE(no_fix));
	}
	if (fix->speed_mm_s != UINT32_MAX) {
		snprintk(speed, sizeof(speed), "Speed %u.%u m/s", fix->speed_mm_s / 1000U,
			 fix->speed_mm_s / 100U % 10U);
	} else {
		snprintk(speed, sizeof(speed), "Speed --");
	}
	if (course_available(fix)) {
		snprintk(course, sizeof(course), "COG %03u deg T", ((fix->bearing_mdeg + 500U) / 1000U) % 360U);
	} else {
		snprintk(course, sizeof(course), fix->speed_mm_s < 600U ? "Move for COG" : "COG --");
	}
	return render_lines(lines, ARRAY_SIZE(lines));
}

static int show_satellite(void)
{
	enum { ROWS_PER_PAGE = 3 };
	struct gnss_satellite received[SATELLITE_CAPACITY];
	struct satellite_summary sky;
	const size_t count = satellites_received(received, &sky);
	char title[15], footer[20];

	snprintk(title, sizeof(title), "Sat signals %u", (unsigned int)count);
	field_header(title, "");
	if (count == 0) {
		char in_view[19];

		ui.satellite_index = 0;

		snprintk(in_view, sizeof(in_view), "%u in view", (unsigned int)sky.visible);
		field_text(5, 23, "No signals", FIELD_AMBER, true);
		field_text(5, 43, in_view, FIELD_MUTED, true);
	} else {
		const size_t pages = DIV_ROUND_UP(count, ROWS_PER_PAGE);
		ui.satellite_index %= pages;
		const size_t page = ui.satellite_index;
		const size_t first = page * ROWS_PER_PAGE;

		for (size_t i = first; i < MIN(first + ROWS_PER_PAGE, count); i++) {
			const struct gnss_satellite *sat = &received[i];
			const unsigned int y = 18 + (i - first) * 14;
			char label[20];

			snprintk(label, sizeof(label), "%-5s %3u  %2u dBHz",
				 satellite_system(sat->system), sat->prn, sat->snr);
			field_text(5, y, label, FIELD_TEXT, true);
		}
		if (pages > 1) {
			snprintk(footer, sizeof(footer), "Hold more %u/%u",
				 (unsigned int)(uint8_t)(page + 1), (unsigned int)(uint8_t)pages);
			draw_hold_footer(footer, "Release for more");
			return field_present(screen);
		}
	}
	snprintk(footer, sizeof(footer), "Tap next / %u view", (unsigned int)sky.visible);
	draw_hold_footer(footer, "Release to stay");
	return field_present(screen);
}

static int show_packets(const struct survey_state *status)
{
	const struct observation *packet = &status->latest_packet;
	char totals[17], stored[17], last[17] = "Awaiting frame", signal[17] = "";
	const char *const lines[] = {"Packets", totals, stored, last, signal};

	snprintk(totals, sizeof(totals), "RX %u", packet->number);
	if (storage_status == 0) {
		if (storage_errors != 0) {
			snprintk(stored, sizeof(stored), "Stored %u E%u",
				 (unsigned int)history_count(), storage_errors);
		} else {
			snprintk(stored, sizeof(stored), "Stored %u", (unsigned int)history_count());
		}
	} else {
		snprintk(stored, sizeof(stored), "Storage error");
	}
	if (packet->number != 0) {
		snprintk(last, sizeof(last), "%uB %s", packet->bytes, packet->tagged ? "GPS tag" : "RF only");
		snprintk(signal, sizeof(signal), "%ddBm %ddB", packet->rssi_dbm, packet->snr_db);
	}
	return render_lines(lines, ARRAY_SIZE(lines));
}

static int show_normal_page(const struct survey_state *status, const char *gnss,
			    int radio_result, bool ble_streaming)
{
	switch (ui.page) {
	case PAGE_GPS:
		return show_gps(status, gnss);
	case PAGE_POSITION:
		return show_position(&status->latest_fix, gnss);
	case PAGE_MOTION:
		return show_motion(&status->latest_fix, gnss);
	case PAGE_SATELLITES:
		return show_satellite();
	case PAGE_PACKETS:
		return show_packets(status);
	case PAGE_TRACKER:
		return show_tracker(radio_result);
	case PAGE_TRACK_MAP:
		return show_track_map(&status->latest_fix, gnss);
	case PAGE_DISCOVER:
	case PAGE_PING:
	case PAGE_TRACK:
	case PAGE_SLEEP:
		return show_action_page();
	case PAGE_STATUS:
		return show_status(status, gnss, radio_result, ble_streaming);
	default:
		return show_nodes(radio_result, ble_streaming);
	}
}

static int show_normal(int radio_result, bool ble_streaming)
{
	const struct survey_state status = survey_snapshot();

	return show_normal_page(&status, gps_status(&status, k_uptime_get()), radio_result,
				ble_streaming);
}

static int show_pairing(int passkey)
{
	char code[17];
	const char *const lines[] = {"Bluetooth PIN", "", code, "", "Enter on iPhone"};

	snprintk(code, sizeof(code), "     %06d", passkey);
	return render_lines(lines, ARRAY_SIZE(lines));
}

static void format_hold_hint(char hint[20], const char *idle, const char *ready)
{
	if (!atomic_get(&button_held)) {
		snprintk(hint, 20, "%s", idle);
	} else if (atomic_get(&button_confirmed)) {
		snprintk(hint, 20, "%s", ready);
	} else {
		const uint32_t elapsed = k_uptime_get_32() - (uint32_t)atomic_get(&button_started_ms);
		const unsigned int tenths = MIN(elapsed, (uint32_t)USER_HOLD_MS) / 100U;

		snprintk(hint, 20, "Hold %u.%u/%u.%us", tenths / 10U, tenths % 10U,
			 USER_HOLD_MS / 1000U, (USER_HOLD_MS / 100U) % 10U);
	}
}

static void draw_hold_footer(const char *idle, const char *ready)
{
	char hint[20];

	format_hold_hint(hint, idle, ready);
	field_fill(0, 63, FIELD_WIDTH, 17, FIELD_BAR);
	field_text(5, 66, hint, atomic_get(&button_confirmed) ? FIELD_GREEN : FIELD_MUTED, true);
}

static void field_header(const char *title, const char *detail)
{
	field_fill(0, 0, FIELD_WIDTH, FIELD_HEIGHT, FIELD_BG);
	field_fill(0, 0, FIELD_WIDTH, 16, FIELD_BAR);
	field_fill(0, 0, 2, 16, FIELD_ACCENT);
	field_text(5, 2, title, FIELD_ACCENT, true);
	field_text(77, 2, detail, FIELD_AMBER, true);
	draw_battery();
}

static int show_tracker(int radio_result)
{
	char key[2 * MESHCORE_KEY_BYTES + 1], target[20], progress[24], signal[21];
	const int64_t now = k_uptime_get();
	const int64_t remaining = next_tracker_ping() - now;

	bin2hex(tracker.key, sizeof(tracker.key), key, sizeof(key));
	snprintk(target, sizeof(target), "%.11s %.6s", tracker.name[0] ? tracker.name : "Repeater", key);
	if (radio_result != 0) {
		snprintk(progress, sizeof(progress), "Radio unavailable");
	} else if (now < ui.feedback_until_ms) {
		snprintk(progress, sizeof(progress), "%s", ui.feedback);
	} else if (exchange.tracked) {
		snprintk(progress, sizeof(progress), "Waiting for reply");
	} else if (remaining > 0) {
		snprintk(progress, sizeof(progress), "Next ping in %u s",
			 DIV_ROUND_UP((uint32_t)remaining, 1000U));
	} else {
		snprintk(progress, sizeof(progress), "Waiting for radio");
	}
	if (tracker.replies > 0) {
		snprintk(signal, sizeof(signal), "%d dBm / %d dB", tracker.last_rssi, tracker.last_snr);
	} else {
		snprintk(signal, sizeof(signal), "No replies yet");
	}
	field_header("Tracker", "");
	field_text(94, 2, "ON", FIELD_GREEN, true);
	field_text(5, 19, target, FIELD_TEXT, true);
	field_text(5, 33, progress, FIELD_AMBER, true);
	field_text(5, 47, signal, tracker.replies > 0 ? FIELD_GREEN : FIELD_MUTED, true);
	draw_hold_footer("Tap map / Hold off", "Release to stop");
	return field_present(screen);
}

static int show_track_map(const struct survey_fix *fix, const char *gnss)
{
	const bool fresh = strcmp(gnss, "fix") == 0;
	const struct track_navigation nav = tracker_navigation(fix, fresh);
	enum { CENTRE_X = 135, CENTRE_Y = 40, MAP_RADIUS = 19 };
	char range[16], turn[16], course[16];
	char footer[20] = "Tap next / Hold off";
	const int64_t now = k_uptime_get();

	field_header("Track map", "");
	field_text(83, 2, "N UP", FIELD_MUTED, true);
	for (int y = -MAP_RADIUS; y <= MAP_RADIUS; y++) {
		for (int x = -MAP_RADIUS; x <= MAP_RADIUS; x++) {
			const int r2 = x * x + y * y;

			if (r2 <= MAP_RADIUS * MAP_RADIUS && r2 >= (MAP_RADIUS - 1) * (MAP_RADIUS - 1)) {
				field_fill(CENTRE_X + x, CENTRE_Y + y, 1, 1, FIELD_MUTED);
			}
		}
	}
	field_fill(CENTRE_X, CENTRE_Y - MAP_RADIUS - 2, 1, 4, FIELD_TEXT);
	if (fresh) {
		field_fill(CENTRE_X - 1, CENTRE_Y - 1, 3, 3, FIELD_ACCENT);
	}
	if (nav.available) {
		const float pixels_per_m = 15.0f / fmaxf(25.0f, nav.distance);
		const int x = CENTRE_X + (int)lroundf(nav.offset.east * pixels_per_m);
		const int y = CENTRE_Y - (int)lroundf(nav.offset.north * pixels_per_m);

		field_fill(x - 2, y - 2, 5, 5, FIELD_AMBER);
		if (x == CENTRE_X && y == CENTRE_Y) {
			field_fill(CENTRE_X, CENTRE_Y, 1, 1, FIELD_ACCENT);
		}
		if (nav.distance < 1000) {
			snprintk(range, sizeof(range), "Est ~%u m", (unsigned int)lroundf(nav.distance));
		} else {
			const unsigned int hectometres = (unsigned int)lroundf(nav.distance / 100.0f);

			snprintk(range, sizeof(range), "~%u.%u km", hectometres / 10U, hectometres % 10U);
		}
		if (!nav.bearing_known) {
			snprintk(turn, sizeof(turn), "Within spread");
		} else if (nav.relative_known) {
			const int angle = abs(nav.relative);

			snprintk(turn, sizeof(turn), angle < 8 ? "Ahead" : "%c %d deg",
				 nav.relative < 0 ? 'L' : 'R', angle);
		} else {
			snprintk(turn, sizeof(turn), "To %03d deg T", nav.bearing);
		}
	} else {
		const char *message = "GPS no fix";

		if (fresh) {
			switch (tracker.position.status) {
			case TRACK_COLLECTING:
				message = "Collect replies";
				break;
			case TRACK_GEOMETRY:
				message = "Change route";
				break;
			case TRACK_POOR_FIT:
				message = "RSSI unstable";
				break;
			case TRACK_AMBIGUOUS:
				message = "Need wider walk";
				break;
			case TRACK_SOLVED:
				message = "Estimate stale";
				break;
			}
		}
		snprintk(range, sizeof(range), "%s", message);
		if (tracker.position.status == TRACK_COLLECTING) {
			snprintk(turn, sizeof(turn), "Points %u/%u", tracker.position.count,
				 TRACK_MIN_SAMPLES);
		} else {
			snprintk(turn, sizeof(turn), "Points %u", tracker.position.count);
		}
	}
	if (now < ui.feedback_until_ms) {
		snprintk(footer, sizeof(footer), "%s", ui.feedback);
	}
	if (fresh && course_available(fix)) {
		const unsigned int degrees = ((fix->bearing_mdeg + 500U) / 1000U) % 360U;
		const float radians = degrees * 0.017453293f;

		snprintk(course, sizeof(course), "COG %03u T", degrees);
		for (int r = 3; r <= 10; r++) {
			field_fill(CENTRE_X + (int)lroundf(r * sinf(radians)),
				   CENTRE_Y - (int)lroundf(r * cosf(radians)), 1, 1, FIELD_ACCENT);
		}
	} else {
		snprintk(course, sizeof(course), "COG --");
	}
	field_text(5, 18, range, nav.available ? FIELD_AMBER : FIELD_MUTED, true);
	field_text(5, 33, turn, FIELD_TEXT, true);
	field_text(5, 48, course, FIELD_ACCENT, true);
	draw_hold_footer(footer, "Release to stop");
	return field_present(screen);
}

static void field_menu_row(size_t row, const char *label, bool selected)
{
	const unsigned int y = 18 + row * 14;

	if (selected) {
		field_fill(3, y, FIELD_WIDTH - 6, 14, FIELD_SELECTED);
		field_fill(3, y, 2, 14, FIELD_ACCENT);
		field_text(7, y + 1, ">", FIELD_ACCENT, true);
	}
	field_text(15, y + 1, label, selected ? FIELD_TEXT : FIELD_MUTED, true);
}

static int show_action_page(void)
{
	char countdown[8] = "", hint[20];
	const int64_t remaining = visible_cooldown(k_uptime_get());

	if (remaining > 0) {
		snprintk(countdown, sizeof(countdown), "TX%us",
			 (unsigned int)MIN(99, DIV_ROUND_UP(remaining, 1000)));
	}
	if (!in_target_picker()) {
		const char *title, *detail, *idle, *ready;

		switch (ui.page) {
		case PAGE_DISCOVER:
			title = "Discover";
			detail = "Find MeshCore nodes";
			idle = "Tap next / Hold TX";
			ready = "Release to discover";
			break;
		case PAGE_PING:
			title = "Ping";
			detail = "Choose a repeater";
			idle = "Tap next / Hold OK";
			ready = "Release to choose";
			break;
		case PAGE_TRACK:
			title = "Track";
			detail = tracker.enabled ? "Tracker is active" : "Ping every 20 s";
			idle = "Tap next / Hold OK";
			ready = "Release to open";
			break;
		default:
			title = "Sleep";
			detail = "USER wakes device";
			idle = "Tap next / Hold OFF";
			ready = "Release to sleep";
			break;
		}
		field_header(title, ui.page == PAGE_DISCOVER || ui.page == PAGE_PING ? countdown : "");
		field_text(5, 26, detail, FIELD_TEXT, true);
		draw_hold_footer(idle, ready);
		return field_present(screen);
	} else if (ui.page == PAGE_REPEATERS) {
		const size_t selected = ui.target_index;
		const size_t last_window = ui.target_count > 1 ? ui.target_count - 2 : 0;
		const size_t first = selected > 0 ? MIN(selected - 1, last_window) : 0;
		char position[12];

		snprintk(position, sizeof(position), "%u/%u", (unsigned int)(uint8_t)(selected + 1),
			 (unsigned int)(uint8_t)(ui.target_count + 1));
		field_header("Repeaters", countdown[0] ? countdown : position);
		for (size_t row = 0; row < 3 && first + row <= ui.target_count; ++row) {
			const size_t index = first + row;
			const struct meshcore_advert *node = repeater_at(index);
			char label[19] = "No longer heard";

			if (index == ui.target_count) {
				snprintk(label, sizeof(label), "Back to page");
			} else if (node != NULL) {
				char key[2 * MESHCORE_KEY_BYTES + 1];

				bin2hex(node->key, sizeof(node->key), key, sizeof(key));
				if (node->name[0]) {
					snprintk(label, sizeof(label), "%.11s %.6s", node->name, key);
				} else {
					snprintk(label, sizeof(label), "Key %.12s", key);
				}
			}
			field_menu_row(row, label, index == selected);
		}
		if (ui.target_count == 0) {
			field_text(5, 37, "No repeaters heard", FIELD_MUTED, true);
		}
		format_hold_hint(hint, "Tap next / Hold OK", "Release to pick");
	} else {
		const struct meshcore_advert *node = repeater_at(ui.target_index);

		field_header(ui.track_selection ? "Track?" : "Ping?", countdown);
		if (node != NULL) {
			char key[2 * MESHCORE_KEY_BYTES + 1];
			char fingerprint[20];

			bin2hex(node->key, sizeof(node->key), key, sizeof(key));
			snprintk(fingerprint, sizeof(fingerprint), "%.8s..%.6s", key, key + 58);
			field_text(5, 21, node->name[0] ? node->name : "Unnamed repeater", FIELD_TEXT, true);
			field_text(5, 37, fingerprint, FIELD_ACCENT, true);
			if (ui.track_selection) {
				format_hold_hint(hint, "Tap back / Hold ON", "Release to track");
			} else {
				format_hold_hint(hint, "Tap back / Hold TX", "Release to ping");
			}
		} else {
			field_text(5, 21, "No longer heard", FIELD_AMBER, true);
			snprintk(hint, sizeof(hint), "Tap to go back");
		}
	}
	field_fill(0, 63, FIELD_WIDTH, 17, FIELD_BAR);
	field_text(5, 66, hint, atomic_get(&button_confirmed) ? FIELD_GREEN : FIELD_MUTED, true);
	return field_present(screen);
}

static bool usb_console_open(void)
{
	uint32_t dtr = 0;

	return device_is_ready(console) &&
		uart_line_ctrl_get(console, UART_LINE_CTRL_DTR, &dtr) == 0 && dtr != 0;
}

static void process_usb(bool open, bool was_open, int *rx_result)
{
	static struct command_line line;
	uint8_t byte;

	if (!open) {
		return;
	}
	if (!was_open) {
		line.used = 0;
		line.discard = false;
	}
	const struct console_outputs output = {.usb = true};

	for (unsigned int i = 0; i < 64 && uart_poll_in(console, &byte) == 0; ++i) {
		const enum command_line_result result = command_line_feed(&line, byte);

		if (result == COMMAND_READY) {
			process_command(output, line.text, rx_result, true);
			return;
		}
		if (result == COMMAND_DROPPED) {
			output_line(output, "USB error=invalid-line\n");
		}
	}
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
	if (device_is_ready(radio)) {
		lora_recv_async(radio, NULL, NULL);
		board_radio_tx_path(false);
	}
	process_frames(outputs, 32);
	finish_exchange();
	if (screen_ready) {
		gpio_pin_set_dt(&backlight, 0);
		display_blanking_on(screen);
	}
	board_power_off();
}

int main(void)
{
	gnss_start_status = board_gnss_start();
	storage_status = history_open();
	diag_storage_status = diag_log_open();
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
	ui.panel_on = screen_init == 0;
	int screen_result = screen_init;
	const int ble_result = ble_console_init();
	struct console_outputs previous = {0};
	int last_screen_passkey = -1;
	int64_t next_screen_ms = 0;
	int64_t next_rx_retry_ms = 0;

	while (true) {
		const int64_t now_ms = k_uptime_get();
		const struct console_outputs outputs = {
			.usb = usb_console_open(),
			.ble_session = ble_console_session(),
		};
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
			(passkey < 0 && (ui.dirty || raw_activity)) ||
			(now_ms >= next_screen_ms && (passkey < 0 || screen_result != 0));
		const int radio_result = config_result == 0 ? rx_result : config_result;

		if (refresh || new_listener) {
			const struct survey_state status = survey_snapshot();
			const char *const gnss = gps_status(&status, k_uptime_get());

			if (refresh) {
				const bool fast_screen = held || ui.page == PAGE_TRACK_MAP || ui.page == PAGE_MOTION;

				next_screen_ms = now_ms + (passkey < 0 && fast_screen ? 100 : 1000);
				const int previous_screen_result = screen_result;

				if (passkey < 0) {
					ui.dirty = false;
				}
				if (screen_init == 0) {
					if (passkey >= 0) {
						screen_result = show_pairing(passkey);
					} else if (in_target_picker()) {
						screen_result = show_action_page();
					} else {
						screen_result = show_normal_page(&status, gnss, radio_result,
										 outputs.ble_session != 0);
					}
				}
				if (IS_ENABLED(CONFIG_MESH_FINDER_PAIRING_DEBUG) && outputs.usb &&
				    (pairing_changed || (passkey >= 0 && screen_result != previous_screen_result))) {
					printk("BLE pairing_screen active=%d rc=%d\n", passkey >= 0, screen_result);
				}
				last_screen_passkey = passkey;
			}

			if (new_listener) {
				print_firmware_version(outputs);
				print_radio_profile(outputs);
				print_gnss_start(outputs);
				output_printf(outputs,
					      "Mesh-Finder stage=7 mode=%s t_ms=%lld ready=%d config=%d rx=%d"
					      " frames=%u tagged=%u gnss=%s gnss_updates=%u sats=%u"
					      " screen=%d console_drops=%ld nodes=%u advert_drops=%ld rejected_adverts=%u"
					      " ble=%d ble_drops=%ld command_drops=%ld controls=signal-pages menu_timeout_s=%u\n",
					      tracker.enabled ? "tracker" : "on-demand", (long long)now_ms,
					      radio_ready, config_result, rx_result,
					      status.latest_packet.number, status.tagged_packets, gnss,
					      status.gnss_updates, status.latest_fix.satellites,
					      screen_result, (long)atomic_get(&console_drops),
					      (unsigned int)nodes.count, (long)atomic_get(&advert_drops),
					      rejected_adverts, ble_result, ble_console_drops(),
					      ble_console_command_drops(), ui.menu_timeout_s);
				output_printf(outputs, "storage init=%d records=%u errors=%u\n",
					      storage_status, (unsigned int)history_count(), storage_errors);
				output_printf(outputs, "diag_log init=%d records=%u errors=%u\n",
					      diag_storage_status, (unsigned int)diag_log_count(), diag_errors);
				const int battery_mv = board_battery_mv();

				if (battery_mv > 0) {
					output_printf(outputs, "battery_mv=%d\n", battery_mv);
				} else {
					output_line(outputs, "battery unavailable\n");
				}
			}
		}

		process_frames(outputs, 8);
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
		struct console_command command;

		if (!sleep_requested && ble_console_read_command(&command) &&
		    command.session == outputs.ble_session && command.session == ble_console_session()) {
			process_command(outputs, command.text, &rx_result, false);
		}
		if (!sleep_requested) {
			process_usb(outputs.usb, previous.usb, &rx_result);
		}
		if (sleep_requested) {
			sleep_requested = false;
			stop_tracker(outputs);
			if (ui.page == PAGE_TRACKER || ui.page == PAGE_TRACK_MAP) {
				return_to_normal(PAGE_STATUS);
			}
			put_to_sleep(outputs, screen_init == 0);
			next_screen_ms = 0;
		} else {
			service_tracker(outputs, &rx_result);
			service_data_export(outputs);
			if (k_uptime_get() >= next_diag_ms) {
				next_diag_ms = k_uptime_get() + 1000;
				log_periodic_snapshot();
			}
		}
		previous = outputs;
		if (!ui.dirty || ble_console_passkey() >= 0) {
			ble_console_wait_for_pairing_change();
		}
	}
}

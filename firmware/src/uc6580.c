/*
 * UART modem setup adapted from Zephyr's gnss_nmea_generic.c.
 * Copyright (c) 2023 Trackunit Corporation
 * Copyright (c) 2023 Bjarki Arge Andreasen
 * Copyright 2023 Google LLC
 * SPDX-License-Identifier: Apache-2.0
 */

#include "uc6580.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/drivers/gnss.h>
#include <zephyr/drivers/gnss/gnss_publish.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/modem/backend/uart.h>
#include <zephyr/modem/chat.h>

#include "gnss_nmea0183.h"
#include "modem_workqueue.h"
#include "satellites.h"

#define RECEIVER_NODE DT_ALIAS(survey_gnss)
/* UFirebird II CFGSYS L1/L5 example, with the documented SBAS bit added. */
#define T096_SIGNAL_MASK UINT32_C(0x00155155)
/* Older UC6580 factory masks can include the now-reserved QZSS L2 bit. */
#define LEGACY_QZSS_L2 BIT(17)
#define RMC_GRACE_MS 350
#define CONFIG_RESTART_MS 2000
#define QUERY_WAIT_MS 1200
#define QUERY_ATTEMPTS 2
#define FAST_PERIOD_MS 100
#define FALLBACK_PERIOD_MS 200

static const struct device *const receiver = DEVICE_DT_GET(RECEIVER_NODE);
static const struct device *const receiver_uart = DEVICE_DT_GET(DT_BUS(RECEIVER_NODE));
static struct modem_backend_uart uart_backend;
static struct modem_chat chat;
static struct modem_pipe *receiver_pipe;
static uint8_t uart_receive[2048], uart_transmit[64], chat_receive[256];
static uint8_t *chat_args[2];

enum { TRACE_GGA, TRACE_RMC, TRACE_TXT, TRACE_GSA, TRACE_GSA_SYSTEM,
       TRACE_GSV = TRACE_GSA_SYSTEM + SATELLITE_TALKERS };
BUILD_ASSERT(UC6580_TRACE_LINES == TRACE_GSV + SATELLITE_TALKERS);

/* Accessed on the modem work queue, except for report snapshots. */
static struct k_spinlock report_lock;
static struct uc6580_report report = {.gga_quality = -1, .ephemeris_level = -1};
static struct uc6580_trace_line trace[UC6580_TRACE_LINES];
static uint32_t reply_mask, reply_generation;
static uint32_t last_gga_utc_ms;
static bool have_gga_utc;
static unsigned int rate_step, rate_request_ms;
static int64_t rate_due_ms;

static struct {
	struct gnss_data gga, rmc;
	int64_t gga_ms, rmc_ms;
	bool pending, rmc_seen, rmc_void;
} epoch;

/* Configuration is driven by the application thread, never the modem worker. */
enum config_step { CONFIG_IDLE, CONFIG_QUERY, CONFIG_WAIT, CONFIG_RECHECK, CONFIG_READBACK };
static struct {
	enum config_step step;
	const char *status;
	uint32_t since_reply, initial_mask, active_mask;
	bool initial_known, active_known;
	unsigned int queries;
	int64_t due_ms;
} configuration = {.status = "off"};

static bool same_utc(const struct gnss_time *a, const struct gnss_time *b)
{
	return a->hour == b->hour && a->minute == b->minute && a->millisecond == b->millisecond;
}

static bool satellite_fix(const struct gnss_data *fix)
{
	return fix->info.fix_status == GNSS_FIX_STATUS_GNSS_FIX ||
		fix->info.fix_status == GNSS_FIX_STATUS_DGNSS_FIX;
}

static void publish_epoch(bool matched)
{
	struct gnss_data data = epoch.gga;

	data.nav_data.speed = UINT32_MAX;
	data.nav_data.bearing = UINT32_MAX;
	epoch.pending = false;
	if (matched && epoch.rmc_void) {
		data = (struct gnss_data){.utc = epoch.gga.utc};
	} else if (matched) {
		data.utc = epoch.rmc.utc;
		data.nav_data.speed = epoch.rmc.nav_data.speed;
		data.nav_data.bearing = epoch.rmc.nav_data.bearing;
	}

	k_spinlock_key_t key = k_spin_lock(&report_lock);

	if (matched) {
		report.paired++;
		report.conflicting += epoch.rmc_void;
	} else if (satellite_fix(&data)) {
		report.gga_only++;
	}
	k_spin_unlock(&report_lock, key);
	gnss_publish_data(receiver, &data);
}

static void publish_gga_only(struct k_work *work)
{
	ARG_UNUSED(work);
	if (epoch.pending) {
		publish_epoch(false);
	}
}

static K_WORK_DELAYABLE_DEFINE(gga_grace, publish_gga_only);

static bool rmc_matches_gga(void)
{
	const int64_t difference = epoch.gga_ms - epoch.rmc_ms;

	return epoch.rmc_seen && difference >= -RMC_GRACE_MS && difference <= RMC_GRACE_MS &&
		same_utc(&epoch.gga.utc, &epoch.rmc.utc);
}

static bool receive_gga(const char **fields, size_t count)
{
	struct gnss_data fix = {0};

	if (count < 12 || strlen(fields[6]) != 1 ||
	    gnss_nmea0183_parse_gga(fields, count, &fix) < 0) {
		return false;
	}
	const bool valid = satellite_fix(&fix);

	if ((valid || fields[1][0] != '\0') &&
	    gnss_nmea0183_parse_hhmmss(fields[1], &fix.utc) < 0) {
		return false;
	}
	if (valid) {
		if ((strcmp(fields[3], "N") != 0 && strcmp(fields[3], "S") != 0) ||
		    (strcmp(fields[5], "E") != 0 && strcmp(fields[5], "W") != 0) ||
		    gnss_nmea0183_ddmm_mmmm_to_ndeg(fields[2], &fix.nav_data.latitude) < 0 ||
		    gnss_nmea0183_ddmm_mmmm_to_ndeg(fields[4], &fix.nav_data.longitude) < 0 ||
		    llabs(fix.nav_data.latitude) > INT64_C(90000000000) ||
		    llabs(fix.nav_data.longitude) > INT64_C(180000000000)) {
			return false;
		}
		if (fields[3][0] == 'S') {
			fix.nav_data.latitude = -fix.nav_data.latitude;
		}
		if (fields[5][0] == 'W') {
			fix.nav_data.longitude = -fix.nav_data.longitude;
		}
	} else {
		/* Avoid carrying over GGA counters, coordinates or DOP on no-fix. */
		fix.info.satellites_cnt = 0;
		fix.info.hdop = 0;
	}

	k_spinlock_key_t key = k_spin_lock(&report_lock);

	if (fields[1][0] != '\0') {
		const uint32_t utc_ms = (fix.utc.hour * 60U + fix.utc.minute) * 60000U +
			fix.utc.millisecond;
		const uint32_t elapsed = (utc_ms + 86400000U - last_gga_utc_ms) % 86400000U;

		if (have_gga_utc && elapsed != 0 && elapsed <= 2000U) {
			report.observed_period_ms = elapsed;
		}
		last_gga_utc_ms = utc_ms;
		have_gga_utc = true;
	}
	report.gga_quality = fix.info.fix_quality;
	report.gga_fix += valid;
	k_spin_unlock(&report_lock, key);

	if (epoch.pending) {
		k_work_cancel_delayable(&gga_grace);
		publish_epoch(false);
	}
	epoch.gga = fix;
	epoch.gga_ms = k_uptime_get();
	epoch.pending = valid;
	const bool matched = valid && rmc_matches_gga();

	if (!valid || matched) {
		k_work_cancel_delayable(&gga_grace);
		publish_epoch(matched);
	} else {
		modem_work_reschedule(&gga_grace, K_MSEC(RMC_GRACE_MS));
	}
	return true;
}

static bool receive_rmc(const char **fields, size_t count)
{
	struct gnss_data navigation = {0};

	if (count < 3 || (strcmp(fields[2], "A") != 0 && strcmp(fields[2], "V") != 0)) {
		return false;
	}
	const bool valid = fields[2][0] == 'A';
	k_spinlock_key_t key = k_spin_lock(&report_lock);

	report.rmc_status = fields[2][0];
	report.rmc_fix += valid;
	k_spin_unlock(&report_lock, key);

	epoch.rmc_seen = false;
	if (!valid && fields[1][0] == '\0') {
		return true;
	}
	if (gnss_nmea0183_parse_hhmmss(fields[1], &navigation.utc) < 0) {
		return false;
	}
	if (valid) {
		if (count < 10) {
			return false;
		}
		/* Preserve the fix when speed or true course is omitted independently. */
		const char *rmc[10];

		memcpy(rmc, fields, sizeof(rmc));
		rmc[7] = fields[7][0] ? fields[7] : "0";
		rmc[8] = fields[8][0] ? fields[8] : "0";
		if (gnss_nmea0183_parse_rmc(rmc, ARRAY_SIZE(rmc), &navigation) < 0) {
			return false;
		}
		if (!fields[7][0]) {
			navigation.nav_data.speed = UINT32_MAX;
		}
		if (!fields[8][0]) {
			navigation.nav_data.bearing = UINT32_MAX;
		}
	}
	epoch.rmc = navigation;
	epoch.rmc_ms = k_uptime_get();
	epoch.rmc_seen = true;
	epoch.rmc_void = !valid;
	if (epoch.pending && rmc_matches_gga()) {
		k_work_cancel_delayable(&gga_grace);
		publish_epoch(true);
	}
	return true;
}

static bool parse_mask(const char *text, uint32_t *mask)
{
	int base = 10;

	if (text[0] == 'h' || text[0] == 'H') {
		text++;
		base = 16;
	}
	const char *digits = base == 16 ? "0123456789abcdefABCDEF" : "0123456789";

	if (*text == '\0' || text[strspn(text, digits)] != '\0') {
		return false;
	}
	const unsigned long long parsed = strtoull(text, NULL, base);

	if (parsed > UINT32_MAX) {
		return false;
	}
	*mask = (uint32_t)parsed;
	return true;
}

static bool valid_sentence(char *line, char **checksum)
{
	if (line[0] != '$' || strnlen(line, sizeof(chat_receive)) >= sizeof(chat_receive) - 1) {
		return false;
	}
	for (const char *ch = line; *ch; ++ch) {
		if (*ch < ' ' || *ch > '~') {
			return false;
		}
	}
	*checksum = strchr(line, '*');
	if (*checksum == NULL || strlen(*checksum + 1) != 2 ||
	    strspn(*checksum + 1, "0123456789abcdefABCDEF") != 2) {
		return false;
	}
	const unsigned long transmitted = strtoul(*checksum + 1, NULL, 16);

	**checksum = '\0';
	const uint8_t actual = gnss_nmea0183_checksum(line + 1);

	**checksum = '*';
	return transmitted == actual;
}

static int trace_slot(const char *line)
{
	if (strncmp(line + 3, "GGA,", 4) == 0) {
		return TRACE_GGA;
	}
	if (strncmp(line + 3, "RMC,", 4) == 0) {
		return TRACE_RMC;
	}
	if (strncmp(line + 3, "GSA,", 4) == 0) {
		return TRACE_GSA;
	}
	if (strncmp(line + 3, "TXT,", 4) == 0) {
		return TRACE_TXT;
	}
	const int talker = satellite_talker(line);

	return strncmp(line + 3, "GSV,", 4) == 0 && talker >= 0 ? TRACE_GSV + talker : -1;
}

static int gsa_slot(const char **fields, size_t count)
{
	/* NMEA 4.11 puts the system ID after twelve satellite fields and the DOP fields. */
	if (count == 19 && strlen(fields[18]) == 1 && fields[18][0] >= '1' && fields[18][0] <= '6') {
		return TRACE_GSA_SYSTEM + fields[18][0] - '1';
	}
	const int talker = satellite_talker(fields[0]);

	return talker < 0 ? TRACE_GSA : TRACE_GSA_SYSTEM + talker;
}

static void on_nmea(struct modem_chat *modem, char **argv, uint16_t argc, void *user_data)
{
	ARG_UNUSED(modem);
	ARG_UNUSED(user_data);
	if (argc != 2 || argv[1][0] != '$' || strlen(argv[1]) < 7) {
		return;
	}
	char *const line = argv[1];
	char *checksum;

	if (!valid_sentence(line, &checksum)) {
		k_spinlock_key_t key = k_spin_lock(&report_lock);

		report.checksum_errors++;
		k_spin_unlock(&report_lock, key);
		return;
	}
	int slot = trace_slot(line);
	const bool standard_size = strlen(line) < UC6580_TRACE_WIDTH;
	char raw[UC6580_TRACE_WIDTH];

	if (slot >= 0 && standard_size) {
		strcpy(raw, line);
	}
	*checksum = '\0';
	const char *fields[24];
	size_t count = 0;

	for (char *field = line; field != NULL; ) {
		if (count == ARRAY_SIZE(fields)) {
			return;
		}
		fields[count++] = field;
		char *comma = strchr(field, ',');

		if (comma != NULL) {
			*comma = '\0';
		}
		field = comma != NULL ? comma + 1 : NULL;
	}
	bool valid = true;

	if (slot == TRACE_GGA) {
		valid = standard_size && receive_gga(fields, count);
	} else if (slot == TRACE_RMC) {
		valid = standard_size && receive_rmc(fields, count);
	} else if (slot == TRACE_GSA) {
		slot = gsa_slot(fields, count);
	} else if (slot >= TRACE_GSV) {
		valid = satellites_record_gsv(fields, count);
	}
	k_spinlock_key_t key = k_spin_lock(&report_lock);

	if (slot >= 0 && standard_size) {
		trace[slot].received_ms = k_uptime_get_32();
		strcpy(trace[slot].text, raw);
	}
	report.gga += slot == TRACE_GGA;
	report.rmc += slot == TRACE_RMC;
	report.gsa += slot >= TRACE_GSA && slot < TRACE_GSV;
	report.txt += slot == TRACE_TXT;
	report.gsv += slot >= TRACE_GSV;
	report.parse_errors += !valid;
	if (slot == TRACE_TXT && count == 5 && strcmp(fields[3], "03") == 0 &&
	    strlen(fields[4]) == 1 && fields[4][0] >= '0' && fields[4][0] <= '2') {
		report.ephemeris_ms = k_uptime_get_32();
		report.ephemeris_level = fields[4][0] - '0';
	}
	if (count == 2 && strcmp(fields[0], "$CFGSYS") == 0 && parse_mask(fields[1], &reply_mask)) {
		reply_generation++;
	} else if (count == 4 && strcmp(fields[0], "$CFGNAV") == 0) {
		uint32_t period;

		if (parse_mask(fields[2], &period)) {
			report.nav_period_ms = period;
		}
	} else if (count >= 5 && strcmp(fields[0], "$PDTINFO") == 0) {
		snprintk(report.product, sizeof(report.product), "%s", fields[1]);
		snprintk(report.capabilities, sizeof(report.capabilities), "%s", fields[2]);
		snprintk(report.firmware, sizeof(report.firmware), "%s", fields[4]);
	} else if (strcmp(fields[0], "$FAIL") == 0) {
		report.fail_replies++;
	}
	k_spin_unlock(&report_lock, key);
}

MODEM_CHAT_MATCHES_DEFINE(nmea_matches, MODEM_CHAT_MATCH("", "", on_nmea));

static int uc6580_init(const struct device *dev)
{
	ARG_UNUSED(dev);
	static uint8_t delimiter[] = {'\r', '\n'};
	const struct modem_backend_uart_config uart_config = {
		.uart = receiver_uart,
		.receive_buf = uart_receive, .receive_buf_size = sizeof(uart_receive),
		.transmit_buf = uart_transmit, .transmit_buf_size = sizeof(uart_transmit),
	};
	const struct modem_chat_config chat_config = {
		.receive_buf = chat_receive, .receive_buf_size = sizeof(chat_receive),
		.delimiter = delimiter, .delimiter_size = sizeof(delimiter),
		.argv = chat_args, .argv_size = ARRAY_SIZE(chat_args),
		.unsol_matches = nmea_matches, .unsol_matches_size = ARRAY_SIZE(nmea_matches),
	};

	if (!device_is_ready(receiver_uart)) {
		return -ENODEV;
	}
	struct modem_pipe *const pipe = modem_backend_uart_init(&uart_backend, &uart_config);

	receiver_pipe = pipe;
	int rc = modem_chat_init(&chat, &chat_config);

	if (rc == 0) {
		rc = modem_pipe_open(pipe, K_SECONDS(10));
	}
	if (rc == 0) {
		rc = modem_chat_attach(&chat, pipe);
		if (rc < 0) {
			modem_pipe_close(pipe, K_SECONDS(10));
		}
	}
	return rc;
}

static DEVICE_API(gnss, uc6580_api) = {};
DEVICE_DT_DEFINE(RECEIVER_NODE, uc6580_init, NULL, NULL, NULL, POST_KERNEL,
		 CONFIG_GNSS_INIT_PRIORITY, &uc6580_api);

void uc6580_start(void)
{
	if (device_is_ready(receiver)) {
		configuration.status = "probing";
		configuration.step = CONFIG_QUERY;
		configuration.due_ms = k_uptime_get() + 800;
	}
}

static void send_command(const char *command)
{
	char framed[40];
	const int length = gnss_nmea0183_snprintk(framed, sizeof(framed) - 2, "%s", command);

	if (length > 0) {
		framed[length] = '\r';
		framed[length + 1] = '\n';
		if (modem_pipe_transmit(receiver_pipe, (const uint8_t *)framed, length + 2) == length + 2) {
			return;
		}
	}
	k_spinlock_key_t key = k_spin_lock(&report_lock);

	report.command_tx_errors++;
	k_spin_unlock(&report_lock, key);
}

static void service_rate(int64_t now)
{
	/* Throttle per-system GSA to 1 Hz to make room for fast GGA and RMC on UART. */
	static const char *const setup[] = {"CFGMSG,0,2,10", "CFGMSG,0,0,1", "CFGMSG,0,4,1"};

	if (rate_step >= ARRAY_SIZE(setup) + 4 || now < rate_due_ms) {
		return;
	}
	rate_due_ms = now + 150;
	if (rate_step < ARRAY_SIZE(setup)) {
		send_command(setup[rate_step++]);
		return;
	}
	switch (rate_step++ - ARRAY_SIZE(setup)) {
	case 0:
		rate_request_ms = FAST_PERIOD_MS;
		send_command("CFGNAV,100,100,100");
		break;
	case 1:
	case 3:
		send_command("CFGNAV");
		rate_due_ms = now + 2000;
		break;
	case 2: {
		k_spinlock_key_t key = k_spin_lock(&report_lock);
		const uint32_t observed = report.observed_period_ms;
		const uint32_t readback = report.nav_period_ms;

		k_spin_unlock(&report_lock, key);
		if (observed == FAST_PERIOD_MS || readback == FAST_PERIOD_MS) {
			rate_step++;
		} else {
			rate_request_ms = FALLBACK_PERIOD_MS;
			send_command("CFGMSG,0,2,5");
			send_command("CFGNAV,200,200,100");
		}
		break;
	}
	}
}

static void query_mask(int64_t now, uint32_t generation, enum config_step wait_for)
{
	configuration.since_reply = generation;
	configuration.step = wait_for;
	configuration.queries++;
	configuration.due_ms = now + QUERY_WAIT_MS;
	send_command("CFGSYS");
}

void uc6580_service(int64_t now)
{
	if (configuration.step == CONFIG_IDLE) {
		if (strcmp(configuration.status, "off") != 0) {
			service_rate(now);
		}
		return;
	}
	k_spinlock_key_t key = k_spin_lock(&report_lock);
	const uint32_t generation = reply_generation;
	const uint32_t mask = reply_mask;
	const bool identified = strncmp(report.product, "UC6580", 6) == 0;
	const bool product_known = report.product[0] != '\0';

	k_spin_unlock(&report_lock, key);
	const bool due = now >= configuration.due_ms;
	const bool replied = generation != configuration.since_reply;

	switch (configuration.step) {
	case CONFIG_QUERY:
		if (due) {
			send_command("PDTINFO");
			query_mask(now, generation, CONFIG_WAIT);
		}
		break;
	case CONFIG_WAIT:
		if (replied && (product_known || due || (mask & T096_SIGNAL_MASK) == T096_SIGNAL_MASK)) {
			configuration.initial_mask = mask;
			configuration.initial_known = true;
			configuration.active_mask = mask;
			configuration.active_known = true;
			configuration.step = CONFIG_IDLE;
			if ((mask & T096_SIGNAL_MASK) == T096_SIGNAL_MASK) {
				configuration.status = "verified";
			} else if (!identified) {
				configuration.status = "identity-unverified";
			} else if ((mask & ~(T096_SIGNAL_MASK | LEGACY_QZSS_L2)) != 0) {
				/* Keep receiver-specific bits, including alternate RF modes. */
				configuration.status = "variant-preserved";
			} else {
				char command[24];

				snprintk(command, sizeof(command), "CFGSYS,h%lX",
					 (unsigned long)T096_SIGNAL_MASK);
				configuration.status = "verifying";
				configuration.active_known = false;
				configuration.step = CONFIG_RECHECK;
				configuration.queries = 0;
				configuration.due_ms = now + CONFIG_RESTART_MS;
				send_command(command);
			}
		} else if (due && configuration.queries < QUERY_ATTEMPTS) {
			query_mask(now, generation, CONFIG_WAIT);
		} else if (due) {
			configuration.status = "query-timeout";
			configuration.step = CONFIG_IDLE;
		}
		break;
	case CONFIG_RECHECK:
		if (due) {
			query_mask(now, generation, CONFIG_READBACK);
		}
		break;
	case CONFIG_READBACK:
		if (replied) {
			configuration.active_mask = mask;
			configuration.active_known = true;
			configuration.status = (mask & T096_SIGNAL_MASK) == T096_SIGNAL_MASK ?
				"verified" : "mask-mismatch";
			configuration.step = CONFIG_IDLE;
		} else if (due && configuration.queries < QUERY_ATTEMPTS) {
			query_mask(now, generation, CONFIG_READBACK);
		} else if (due) {
			configuration.status = "verify-timeout";
			configuration.step = CONFIG_IDLE;
		}
		break;
	case CONFIG_IDLE:
		break;
	}
}

int uc6580_recheck(void)
{
	if (!device_is_ready(receiver) || strcmp(configuration.status, "off") == 0) {
		return -ENODEV;
	}
	if (configuration.step != CONFIG_IDLE) {
		return -EBUSY;
	}
	k_spinlock_key_t key = k_spin_lock(&report_lock);
	const uint32_t generation = reply_generation;

	k_spin_unlock(&report_lock, key);
	configuration.status = "checking";
	configuration.active_known = false;
	configuration.queries = 0;
	query_mask(k_uptime_get(), generation, CONFIG_READBACK);
	return 0;
}

int64_t uc6580_fix_ingress_ms(void)
{
	/* Read synchronously from the GNSS publish callback. */
	return epoch.gga_ms;
}

void uc6580_read_report(struct uc6580_report *snapshot)
{
	k_spinlock_key_t key = k_spin_lock(&report_lock);

	*snapshot = report;
	k_spin_unlock(&report_lock, key);
	snapshot->configuration = configuration.status;
	snapshot->requested_period_ms = rate_request_ms;
	snapshot->initial_mask = configuration.initial_mask;
	snapshot->active_mask = configuration.active_mask;
	snapshot->requested_mask = T096_SIGNAL_MASK;
	snapshot->initial_known = configuration.initial_known;
	snapshot->active_known = configuration.active_known;
}

void uc6580_read_trace(struct uc6580_trace_line snapshot[UC6580_TRACE_LINES])
{
	k_spinlock_key_t key = k_spin_lock(&report_lock);

	memcpy(snapshot, trace, sizeof(trace));
	k_spin_unlock(&report_lock, key);
}

#include <stdio.h>
#include <string.h>

#include "diag_record.h"

static int failures;

#define CHECK(cond, name)                                                        \
	do {                                                                      \
		if (!(cond)) {                                                    \
			printf("FAIL %s (%s:%d)\n", name, __FILE__, __LINE__);    \
			failures++;                                               \
		} else {                                                          \
			printf("ok   %s\n", name);                                \
		}                                                                 \
	} while (0)

static void fill_snapshot(struct diag_snapshot *s)
{
	memset(s, 0, sizeof(*s));
	s->t_ms = 123456;
	s->fix_state = FIX_FRESH;
	s->fix.valid = true;
	s->fix.status = 1;
	s->fix.quality = 1;
	s->fix.latitude_ndeg = INT64_C(45555706333);
	s->fix.longitude_ndeg = INT64_C(6740204333);
	s->fix.altitude_mm = 1362800;
	s->fix.hdop_milli = 4620;
	s->fix.satellites = 7;
	s->fix.speed_mm_s = 1234;
	s->fix.bearing_mdeg = 90000;
	s->fix.utc_ms_of_day = 35058000;
	s->fix.utc_year = 26;
	s->fix.utc_month = 12;
	s->fix.utc_day = 24;
	s->cog_valid = true;
	s->updates = 19;
	s->rx = 7;
	s->tagged = 3;
	s->stored = 125;
	s->used = 7;
	s->visible = 2;
	s->signal_rows = 2;
	s->measured = 1;
	s->peak_cn0 = 44;
	s->boot_peak_cn0 = 49;
	s->last_signal_age_ms = 1200;
	s->ttff_ms = 45000;
	s->fix_age_ms = 473;
	s->battery_mv = 4234;
	s->nodes = 1;
	s->storage_errors = 0;
	s->console_drops = 0;
	s->advert_drops = 0;
	s->rejected_adverts = 0;
	s->ble_drops = 0;
	s->command_drops = 0;
	s->diag_errors = 0;
	s->tracker.enabled = true;
	s->tracker.status = TRACK_SOLVED;
	s->tracker.count = 2;
	s->tracker.next = 2;
	s->tracker.inliers = 2;
	s->tracker.replies = 2;
	s->tracker.sent = 2;
	for (size_t i = 0; i < sizeof(s->tracker.key); i++) {
		s->tracker.key[i] = (uint8_t)(i + 1);
	}
	s->tracker.lat_ndeg = INT64_C(45555000000);
	s->tracker.lon_ndeg = INT64_C(6740000000);
	s->tracker.last_sample_ms = 120000;
	s->tracker.estimate_east = 35.25f;
	s->tracker.estimate_north = -25.5f;
	s->tracker.east_scale = 0.079f;
	s->tracker.error_m = 12.5f;
	s->tracker.path_loss = 2.8f;
	s->tracker.reference_dbm = -40.25f;
	s->tracker.residual_db = 1.75f;
	s->tracker.map_fix = true;
	s->tracker.map_estimate = true;
	s->tracker.map_relative_known = true;
	s->tracker.map_distance = 42;
	s->tracker.map_bearing = 123;
	s->tracker.map_relative = -45;
	s->tracker.map_east = 30;
	s->tracker.map_north = -20;
	s->tracker.sample_count = 2;
	s->tracker.samples[0] = 11;
	s->tracker.samples[1] = 12;
}

static void test_periodic(void)
{
	uint8_t buffer[DIAG_MAX_RECORD_SIZE];
	struct diag_record_view in = {
		.id = 7,
		.boot = 3,
		.kind = DIAG_RECORD_PERIODIC,
		.event = DIAG_EVENT_NONE,
		.satellite_count = 2,
	};
	struct diag_record_view out;

	fill_snapshot(&in.snapshot);
	in.snapshot.tracker.sample_count = 0;
	in.satellites[0] = (struct diag_satellite){
		.system = 1u << 0, .prn = 10, .snr = 0, .elevation = 20,
		.azimuth = 311, .is_tracked = 0, .is_corrected = 0, .has_signal = 0,
	};
	in.satellites[1] = (struct diag_satellite){
		.system = 1u << 3, .prn = 230, .snr = 39, .elevation = 73,
		.azimuth = 359, .is_tracked = 1, .is_corrected = 1, .has_signal = 1,
	};
	size_t length = diag_record_pack(buffer, sizeof(buffer), &in);

	CHECK(length == 252 && length % 4 == 0, "periodic record length aligned");
	CHECK(diag_record_valid(buffer, length, NULL), "periodic record valid");
	CHECK(diag_record_unpack(buffer, length, &out), "periodic record unpacks");
	CHECK(out.id == 7 && out.boot == 3 && out.snapshot.t_ms == 123456,
	      "periodic ids and time round trip");
	CHECK(out.snapshot.fix.valid && out.snapshot.fix.utc_day == 24 &&
	      out.snapshot.fix.hdop_milli == 4620, "GNSS fix fields round trip");
	CHECK(out.snapshot.fix.latitude_ndeg == INT64_C(45555706333) &&
	      out.snapshot.battery_mv == 4234 && out.snapshot.measured == 1,
	      "position and signal summary round trip");
	CHECK(out.snapshot.tracker.status == TRACK_SOLVED &&
	      out.snapshot.tracker.samples[0] == 0, "periodic tracker summary round trip");
	CHECK(out.satellite_count == 2 &&
	      out.satellites[0].system == (1u << 0) && out.satellites[0].azimuth == 311 &&
	      out.satellites[0].has_signal == 0, "empty satellite row round trip");
	CHECK(out.satellites[1].system == (1u << 3) && out.satellites[1].prn == 230 &&
	      out.satellites[1].snr == 39 && out.satellites[1].elevation == 73 &&
	      out.satellites[1].azimuth == 359 && out.satellites[1].has_signal == 1 &&
	      out.satellites[1].is_corrected == 1, "measured satellite row round trip");
	buffer[length - 1] ^= 0x01;
	CHECK(!diag_record_valid(buffer, length, NULL), "corrupt CRC rejected");
}

static void test_tracker_event(void)
{
	uint8_t buffer[DIAG_MAX_RECORD_SIZE];
	struct diag_record_view in = {
		.id = 9,
		.boot = 3,
		.kind = DIAG_RECORD_TRACKER,
		.event = DIAG_EVENT_REPLY,
	};
	struct diag_record_view out;

	fill_snapshot(&in.snapshot);
	size_t length = diag_record_pack(buffer, sizeof(buffer), &in);

	CHECK(length == 280 && length % 4 == 0, "tracker event length aligned");
	CHECK(diag_record_unpack(buffer, length, &out), "tracker event unpacks");
	CHECK(out.kind == DIAG_RECORD_TRACKER && out.event == DIAG_EVENT_REPLY,
	      "tracker event kind and code");
	CHECK(memcmp(out.snapshot.tracker.key, in.snapshot.tracker.key,
		     sizeof(in.snapshot.tracker.key)) == 0, "tracker key round trip");
	CHECK(out.snapshot.tracker.sample_count == 2 &&
	      out.snapshot.tracker.samples[0] == 11 && out.snapshot.tracker.samples[1] == 12,
	      "tracker samples round trip");
	CHECK(out.snapshot.tracker.estimate_east == 35.25f &&
	      out.snapshot.tracker.map_relative == -45, "tracker floats and map round trip");
	length = diag_record_pack(buffer, 10, &in);
	CHECK(length == 0, "short buffer rejected");
}

static void test_all_counts_aligned(void)
{
	uint8_t buffer[DIAG_MAX_RECORD_SIZE];
	struct diag_record_view in = {
		.id = 10,
		.boot = 3,
		.kind = DIAG_RECORD_PERIODIC,
	};

	fill_snapshot(&in.snapshot);
	in.snapshot.tracker.sample_count = 0;
	bool aligned = true;

	for (unsigned int count = 0; count <= DIAG_MAX_SATELLITES; count++) {
		in.satellite_count = (uint8_t)count;
		size_t length = diag_record_pack(buffer, sizeof(buffer), &in);

		aligned = aligned && length % 4 == 0 && diag_record_valid(buffer, length, NULL);
	}
	CHECK(aligned, "periodic record aligns for every satellite count");
	aligned = true;
	for (unsigned int samples = 0; samples <= TRACK_SAMPLE_CAPACITY; samples++) {
		in.kind = DIAG_RECORD_TRACKER;
		in.satellite_count = 0;
		in.snapshot.tracker.sample_count = samples;
		size_t length = diag_record_pack(buffer, sizeof(buffer), &in);

		aligned = aligned && length % 4 == 0 && diag_record_valid(buffer, length, NULL);
		in.kind = DIAG_RECORD_PERIODIC;
		in.snapshot.tracker.sample_count = 0;
	}
	CHECK(aligned, "tracker record aligns for every sample count");
}

int main(void)
{
	test_periodic();
	test_tracker_event();
	test_all_counts_aligned();
	printf(failures ? "%d failure(s)\n" : "all diagnostic record checks passed\n", failures);
	return failures ? 1 : 0;
}

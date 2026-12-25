#include <math.h>
#include <stdio.h>
#include <string.h>

#include "survey.h"
#include "tracker_position.h"

#define METRES_PER_NDEG 0.000111195f
#define RAD_PER_NDEG 0.00000000001745329252f
#define BASE_LAT INT64_C(45555000000)
#define BASE_LON INT64_C(6740000000)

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

static int64_t lat_for(float north)
{
	return BASE_LAT + llroundf(north / METRES_PER_NDEG);
}

static int64_t lon_for(float east)
{
	const float scale = METRES_PER_NDEG * cosf((float)BASE_LAT * RAD_PER_NDEG);

	return BASE_LON + llroundf(east / scale);
}

static struct observation make_packet(float east, float north, float rssi, uint32_t number)
{
	struct observation packet = {
		.number = number,
		.received_ms = 1000 + (int64_t)number * 20000,
		.bytes = 22,
		.rssi_dbm = (int16_t)lroundf(rssi),
		.snr_db = 8,
		.tagged = true,
	};

	packet.fix.latitude_ndeg = lat_for(north);
	packet.fix.longitude_ndeg = lon_for(east);
	packet.fix.hdop_milli = 1500;
	packet.fix.satellites = 10;
	packet.fix.valid = true;
	return packet;
}

static void add_packet(struct track_position *track, struct observation packet)
{
	track_record(track, &packet);
}

static float model_rssi(float east, float north, float target_east, float target_north,
			float reference, float exponent)
{
	const float distance = hypotf(east - target_east, north - target_north);

	return roundf(reference - 10.0f * exponent * log10f(distance));
}

static struct track_point estimate_point(const struct track_position *track)
{
	int64_t lat, lon;

	track_coordinates(track, &lat, &lon);
	return (struct track_point){
		.east = (float)(lon - BASE_LON) * track->east_scale,
		.north = (float)(lat - BASE_LAT) * METRES_PER_NDEG,
	};
}

/* Walk the edge of a 150 m by 100 m rectangle centred on the base point.
 * A ring centred on the base point is not used: with unknown reference RSSI
 * and exponent it has an exact inverted solution. */
static void route_point(unsigned int i, unsigned int count, float *east, float *north)
{
	const float corners[4][2] = {{-75, -50}, {75, -50}, {75, 50}, {-75, 50}};
	const float t_total = 4.0f * (float)i / (float)count;
	const int segment = (int)t_total;
	const float t = t_total - (float)segment;
	const int a = segment % 4, b = (segment + 1) % 4;

	*east = corners[a][0] + (corners[b][0] - corners[a][0]) * t;
	*north = corners[a][1] + (corners[b][1] - corners[a][1]) * t;
}

static void add_route(struct track_position *track, unsigned int count, float target_east,
		      float target_north, float reference, float exponent, int outlier,
		      bool jitter)
{
	for (unsigned int i = 0; i < count; i++) {
		float east, north;

		route_point(i, count, &east, &north);
		if (jitter) {
			const float offset = (i % 3 == 0) ? 1.0f : ((i % 3 == 1) ? -1.0f : 0.0f);

			east += offset;
			north -= offset;
		}
		float rssi = model_rssi(east, north, target_east, target_north, reference,
					exponent);

		if ((int)i == outlier) {
			rssi += 19.0f;
		}
		add_packet(track, make_packet(east, north, rssi, i + 1));
	}
}

static void test_synthetic_solution(void)
{
	static struct track_position track;
	const float target_east = 35.0f, target_north = -25.0f;

	memset(&track, 0, sizeof(track));
	add_route(&track, 12, target_east, target_north, -40.0f, 2.8f, -1, false);
	const struct track_point estimate = estimate_point(&track);
	const float error = hypotf(estimate.east - target_east, estimate.north - target_north);

	CHECK(track.status == TRACK_SOLVED, "synthetic route solves");
	CHECK(error < 3.0f, "synthetic position error below 3 m");
	CHECK(fabsf(track.path_loss - 2.8f) < 0.2f, "synthetic exponent recovered");
	CHECK(fabsf(track.reference_dbm + 40.0f) < 3.0f, "synthetic reference RSSI recovered");
}

static void test_other_model_parameters(void)
{
	static struct track_position track;
	const float target_east = 30.0f, target_north = 20.0f;

	memset(&track, 0, sizeof(track));
	add_route(&track, 14, target_east, target_north, -38.0f, 3.0f, -1, false);
	const struct track_point estimate = estimate_point(&track);
	const float error = hypotf(estimate.east - target_east, estimate.north - target_north);

	CHECK(track.status == TRACK_SOLVED, "different power and exponent solve");
	CHECK(error < 3.0f, "different power and exponent position error");
}

static void test_outlier(void)
{
	static struct track_position track;
	const float target_east = 25.0f, target_north = 20.0f;

	memset(&track, 0, sizeof(track));
	add_route(&track, 20, target_east, target_north, -36.0f, 2.6f, 5, true);
	const struct track_point estimate = estimate_point(&track);
	const float error = hypotf(estimate.east - target_east, estimate.north - target_north);

	CHECK(track.status == TRACK_SOLVED, "noisy route with outlier solves");
	CHECK(error < 4.0f, "outlier position error");
	CHECK(track.inliers >= 19, "outlier excluded from inliers");
}

static void test_geometry(void)
{
	static struct track_position track;

	memset(&track, 0, sizeof(track));
	for (int i = 0; i < 9; i++) {
		const float east = -100.0f + 25.0f * (float)i;
		const float rssi = model_rssi(east, 0.0f, 40.0f, 60.0f, -38.0f, 2.7f);

		add_packet(&track, make_packet(east, 0.0f, rssi, (uint32_t)i + 1));
	}
	CHECK(track.status == TRACK_GEOMETRY, "straight route reports poor geometry");
}

static void test_gates_and_rollover(void)
{
	static struct track_position track;
	struct observation packet = make_packet(10.0f, 0.0f, -50.0f, 1);

	memset(&track, 0, sizeof(track));
	packet.tagged = false;
	track_record(&track, &packet);
	CHECK(track.count == 0, "untagged packet rejected");

	packet = make_packet(10.0f, 0.0f, -50.0f, 1);
	packet.fix.hdop_milli = 0;
	track_record(&track, &packet);
	CHECK(track.count == 0, "zero HDOP rejected");

	packet = make_packet(10.0f, 0.0f, -50.0f, 1);
	packet.fix.hdop_milli = 4001;
	track_record(&track, &packet);
	CHECK(track.count == 0, "high HDOP rejected");

	packet = make_packet(10.0f, 0.0f, -50.0f, 1);
	packet.fix.latitude_ndeg = INT64_C(85000000001);
	track_record(&track, &packet);
	CHECK(track.count == 0, "high latitude rejected");

	packet = make_packet(10.0f, 0.0f, -50.0f, 1);
	packet.fix.hdop_milli = 4000;
	track_record(&track, &packet);
	CHECK(track.count == 1, "boundary HDOP accepted");

	add_packet(&track, make_packet(10.0f, 5.0f, -50.0f, 2));
	CHECK(track.count == 2, "close reply accepted");
	add_packet(&track, make_packet(10.0f, 0.0f, -48.0f, 3));
	CHECK(track.count == 3, "reply at existing point accepted");

	for (unsigned int i = 1; i <= TRACK_SAMPLE_CAPACITY + 6; i++) {
		const float east = 200.0f + 25.0f * (float)i;

		add_packet(&track, make_packet(east, 0.0f, -50.0f, i + 3));
	}
	CHECK(track.count == TRACK_SAMPLE_CAPACITY, "sample capacity held");
	CHECK(track.next == (3 + TRACK_SAMPLE_CAPACITY + 6) % TRACK_SAMPLE_CAPACITY,
	      "ring next pointer advances");
}

static void test_survey_fix_age(void)
{
	struct survey_state state = {0};
	struct survey_fix fix = {
		.acquired_ms = 10000,
		.latitude_ndeg = BASE_LAT,
		.longitude_ndeg = BASE_LON,
		.satellites = 9,
		.status = 1,
		.quality = 1,
		.valid = true,
	};
	struct observation packet;

	CHECK(survey_fix_state(&state, 10000) == FIX_WAITING, "waiting before first update");
	survey_update_fix(&state, &fix);
	CHECK(survey_fix_state(&state, 12500) == FIX_FRESH, "fix fresh within 2.5 s");
	CHECK(survey_fix_state(&state, 12501) == FIX_STALE, "fix stale after 2.5 s");
	packet = survey_observe(&state, 12500, 22, -50, 8);
	CHECK(packet.tagged && packet.fix.acquired_ms == 10000, "fresh packet tagged");
	packet = survey_observe(&state, 12501, 22, -50, 8);
	CHECK(!packet.tagged, "stale packet not tagged");
	fix.valid = false;
	survey_update_fix(&state, &fix);
	CHECK(survey_fix_state(&state, 13000) == FIX_UNAVAILABLE, "invalid fix unavailable");
}

int main(void)
{
	test_synthetic_solution();
	test_other_model_parameters();
	test_outlier();
	test_geometry();
	test_gates_and_rollover();
	test_survey_fix_age();
	printf(failures ? "%d failure(s)\n" : "all host checks passed\n", failures);
	return failures ? 1 : 0;
}

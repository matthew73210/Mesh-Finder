#include "tracker_position.h"

#include <math.h>

#define METRES_PER_NDEG 0.000111195f
#define RAD_PER_NDEG 0.00000000001745329252f

struct track_point track_project(const struct track_position *track, const struct survey_fix *fix)
{
	int64_t lon_delta = fix->longitude_ndeg - track->lon_ndeg;

	if (lon_delta > INT64_C(180000000000)) {
		lon_delta -= INT64_C(360000000000);
	} else if (lon_delta < -INT64_C(180000000000)) {
		lon_delta += INT64_C(360000000000);
	}
	return (struct track_point){
		.east = (float)lon_delta * track->east_scale,
		.north = (float)(fix->latitude_ndeg - track->lat_ndeg) * METRES_PER_NDEG,
	};
}

static float distance_squared(struct track_point a, struct track_point b)
{
	const float east = a.east - b.east;
	const float north = a.north - b.north;

	return east * east + north * north;
}

static float mean_error(const struct track_position *track, struct track_point point)
{
	float sum = 0, squares = 0;

	for (unsigned int i = 0; i < track->count; i++) {
		const struct track_sample *sample = &track->samples[i];
		const float range_squared = fmaxf(25.0f, distance_squared(point, sample->position));
		/* Path-loss exponent 2. Remove the fitted power intercept from the residuals. */
		const float residual = sample->rssi + 10.0f * log10f(range_squared);

		sum += residual;
		squares += residual * residual;
	}
	const float mean = sum / (float)track->count;

	return fmaxf(0, squares / (float)track->count - mean * mean);
}

static void fit_position(struct track_position *track)
{
	track->estimated = false;
	if (track->count < 6) {
		return;
	}

	struct track_point centre = {0};

	for (unsigned int i = 0; i < track->count; i++) {
		centre.east += track->samples[i].position.east;
		centre.north += track->samples[i].position.north;
	}
	centre.east /= (float)track->count;
	centre.north /= (float)track->count;

	float ee = 0, nn = 0, en = 0;

	for (unsigned int i = 0; i < track->count; i++) {
		const float e = track->samples[i].position.east - centre.east;
		const float n = track->samples[i].position.north - centre.north;

		ee += e * e;
		nn += n * n;
		en += e * n;
	}
	const float trace = ee + nn;
	const float minor = (trace - hypotf(ee - nn, 2 * en)) / (2 * (float)track->count);

	/* A single straight walk leaves the opposite side of the line ambiguous. */
	if (minor < 100.0f) {
		return;
	}
	const float radius = 3 * sqrtf(trace / (float)track->count);
	const float spacing = radius / 8;
	float coarse[17][17];
	struct track_point best = centre;
	float error = INFINITY;

	for (int y = -8; y <= 8; y++) {
		for (int x = -8; x <= 8; x++) {
			const struct track_point point = {centre.east + x * spacing,
							  centre.north + y * spacing};
			const float score = mean_error(track, point);

			coarse[y + 8][x + 8] = score;
			if (score < error) {
				best = point;
				error = score;
			}
		}
	}

	const struct track_point coarse_best = best;

	for (int y = -4; y <= 4; y++) {
		for (int x = -4; x <= 4; x++) {
			const struct track_point point = {coarse_best.east + x * spacing / 4,
							  coarse_best.north + y * spacing / 4};
			const float score = mean_error(track, point);

			if (score < error) {
				best = point;
				error = score;
			}
		}
	}
	float spread = spacing / 2;

	for (int y = -8; y <= 8; y++) {
		for (int x = -8; x <= 8; x++) {
			if (coarse[y + 8][x + 8] <= error + 4.0f) {
				const struct track_point point = {centre.east + x * spacing,
								  centre.north + y * spacing};

				if (x == -8 || x == 8 || y == -8 || y == 8) {
					return;
				}
				spread = fmaxf(spread, sqrtf(distance_squared(point, best)));
			}
		}
	}

	if (error <= 36.0f && spread < radius / 2 &&
	    fabsf(best.east - centre.east) < radius && fabsf(best.north - centre.north) < radius) {
		track->estimate = best;
		track->error_m = spread;
		track->estimated = true;
	}
}

void track_record(struct track_position *track, const struct observation *packet)
{
	if (!packet->tagged || packet->fix.hdop_milli == 0 || packet->fix.hdop_milli > 4000) {
		return;
	}
	if (track->count == 0) {
		track->lat_ndeg = packet->fix.latitude_ndeg;
		track->lon_ndeg = packet->fix.longitude_ndeg;
		track->east_scale = METRES_PER_NDEG * cosf((float)track->lat_ndeg * RAD_PER_NDEG);
	}
	const struct track_point point = track_project(track, &packet->fix);

	for (unsigned int i = 0; i < track->count; i++) {
		if (distance_squared(point, track->samples[i].position) < 100.0f) {
			return;
		}
	}
	track->samples[track->next] = (struct track_sample){point, packet->rssi_dbm};
	track->next = (track->next + 1U) % TRACK_SAMPLE_CAPACITY;
	if (track->count < TRACK_SAMPLE_CAPACITY) {
		track->count++;
	}
	track->last_sample_ms = packet->received_ms;
	fit_position(track);
}

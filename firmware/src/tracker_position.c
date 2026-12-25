#include "tracker_position.h"

#include <math.h>
#include <stdlib.h>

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

void track_coordinates(const struct track_position *track, int64_t *lat_ndeg, int64_t *lon_ndeg)
{
	*lat_ndeg = track->lat_ndeg + llroundf(track->estimate.north / METRES_PER_NDEG);
	*lon_ndeg = track->lon_ndeg + llroundf(track->estimate.east / track->east_scale);
	if (*lon_ndeg > INT64_C(180000000000)) {
		*lon_ndeg -= INT64_C(360000000000);
	} else if (*lon_ndeg < -INT64_C(180000000000)) {
		*lon_ndeg += INT64_C(360000000000);
	}
}

const char *track_fit_status_name(enum track_fit_status status)
{
	static const char *const names[] = {
		[TRACK_COLLECTING] = "collecting", [TRACK_GEOMETRY] = "poor-geometry",
		[TRACK_POOR_FIT] = "poor-fit", [TRACK_AMBIGUOUS] = "ambiguous",
		[TRACK_SOLVED] = "solved",
	};

	return names[status];
}

struct signal_fit {
	float loss, exponent, intercept;
	unsigned int inliers;
};

#define HUBER_DB 4.0f

static struct signal_fit fit_signals(const struct track_position *track, struct track_point point)
{
	float log_range[TRACK_SAMPLE_CAPACITY];
	struct signal_fit fit = {0};

	for (unsigned int i = 0; i < track->count; i++) {
		const float range2 = distance_squared(point, track->samples[i].position);

		log_range[i] = 5 * log10f(fmaxf(25.0f, range2));
	}
	/* RSSI = intercept - exponent * 10 log10(distance). Profile out both
	 * unknown parameters at this candidate using bounded Huber regression. */
	for (unsigned int pass = 0; pass < 4; pass++) {
		float sum = 0, x = 0, y = 0, xx = 0, xy = 0;

		for (unsigned int i = 0; i < track->count; i++) {
			const float rssi = track->samples[i].rssi;
			const float range = log_range[i];
			const float residual = rssi - fit.intercept + fit.exponent * range;
			const float w = pass == 0 ? 1 : HUBER_DB / fmaxf(HUBER_DB, fabsf(residual));

			sum += w;
			x += w * range;
			y += w * rssi;
			xx += w * range * range;
			xy += w * range * rssi;
		}
		const float variance = xx - x * x / sum;

		if (variance < 0.01f) {
			return (struct signal_fit){.loss = INFINITY};
		}
		fit.exponent = fminf(5.0f, fmaxf(1.0f, (x * y / sum - xy) / variance));
		fit.intercept = (y + fit.exponent * x) / sum;
	}
	for (unsigned int i = 0; i < track->count; i++) {
		const float error = fabsf(track->samples[i].rssi - fit.intercept +
					  fit.exponent * log_range[i]);

		fit.inliers += error <= HUBER_DB;
		fit.loss += error <= HUBER_DB ? error * error : HUBER_DB * (2 * error - HUBER_DB);
	}
	fit.loss /= (float)track->count;
	return fit;
}

static struct track_point grid_point(struct track_point centre, float step, int x, int y)
{
	return (struct track_point){centre.east + x * step, centre.north + y * step};
}

static void fit_position(struct track_position *track)
{
	track->status = TRACK_COLLECTING;
	if (track->count < TRACK_MIN_SAMPLES) {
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

	/* Reject a route with less than 10 m of cross-track standard deviation. */
	if (minor < 100.0f) {
		track->status = TRACK_GEOMETRY;
		return;
	}
	enum { HALF_GRID = 8, GRID_WIDTH = 2 * HALF_GRID + 1 };
	const float radius = 3 * sqrtf(trace / (float)track->count);
	const float spacing = radius / HALF_GRID;
	float coarse[GRID_WIDTH][GRID_WIDTH];
	struct track_point best = centre;
	struct signal_fit best_fit = {.loss = INFINITY};

	for (int y = -HALF_GRID; y <= HALF_GRID; y++) {
		for (int x = -HALF_GRID; x <= HALF_GRID; x++) {
			const struct track_point point = grid_point(centre, spacing, x, y);
			const struct signal_fit fit = fit_signals(track, point);

			coarse[y + HALF_GRID][x + HALF_GRID] = fit.loss;
			if (fit.loss < best_fit.loss) {
				best = point;
				best_fit = fit;
			}
		}
	}
	float fine_step = spacing;

	for (int level = 0; level < 3; level++) {
		const struct track_point pivot = best;

		fine_step /= 3;
		for (int y = -3; y <= 3; y++) {
			for (int x = -3; x <= 3; x++) {
				const struct track_point point = grid_point(pivot, fine_step, x, y);

				if (fabsf(point.east - centre.east) > radius ||
				    fabsf(point.north - centre.north) > radius) {
					continue;
				}
				const struct signal_fit fit = fit_signals(track, point);

				if (fit.loss < best_fit.loss) {
					best = point;
					best_fit = fit;
				}
			}
		}
	}
	if (best_fit.loss > 36 || best_fit.inliers * 4 < track->count * 3) {
		track->status = TRACK_POOR_FIT;
		return;
	}

	const float limit = best_fit.loss + fmaxf(1.0f, 4 * best_fit.loss / (track->count - 4));
	float spread = spacing / 2;

	for (int y = -HALF_GRID; y <= HALF_GRID; y++) {
		for (int x = -HALF_GRID; x <= HALF_GRID; x++) {
			if (coarse[y + HALF_GRID][x + HALF_GRID] > limit) {
				continue;
			}
			if (abs(x) == HALF_GRID || abs(y) == HALF_GRID) {
				track->status = TRACK_AMBIGUOUS;
				return;
			}
			const struct track_point point = grid_point(centre, spacing, x, y);

			spread = fmaxf(spread, sqrtf(distance_squared(point, best)) + spacing / 2);
		}
	}
	if (spread >= radius / 2 || fabsf(best.east - centre.east) >= radius - fine_step ||
	    fabsf(best.north - centre.north) >= radius - fine_step ||
	    best_fit.exponent <= 1.01f || best_fit.exponent >= 4.99f) {
		track->status = TRACK_AMBIGUOUS;
		return;
	}
	track->estimate = best;
	track->error_m = spread;
	track->path_loss = best_fit.exponent;
	track->reference_dbm = best_fit.intercept;
	track->residual_db = sqrtf(best_fit.loss);
	track->inliers = best_fit.inliers;
	track->status = TRACK_SOLVED;
}

void track_record(struct track_position *track, const struct observation *packet)
{
	if (!packet->tagged || packet->fix.hdop_milli == 0 || packet->fix.hdop_milli > 4000 ||
	    llabs(packet->fix.latitude_ndeg) > INT64_C(85000000000)) {
		return;
	}
	if (track->count == 0) {
		track->lat_ndeg = packet->fix.latitude_ndeg;
		track->lon_ndeg = packet->fix.longitude_ndeg;
		track->east_scale = METRES_PER_NDEG * cosf((float)track->lat_ndeg * RAD_PER_NDEG);
	}
	const struct track_point point = track_project(track, &packet->fix);

	if (distance_squared(point, (struct track_point){0}) > 20000.0f * 20000.0f) {
		return;
	}
	for (unsigned int i = 0; i < track->count; i++) {
		if (distance_squared(point, track->samples[i].position) < 100.0f) {
			return;
		}
	}
	track->samples[track->next] = (struct track_sample){
		.position = point, .rssi = packet->rssi_dbm, .packet = packet->number,
	};
	track->next = (track->next + 1U) % TRACK_SAMPLE_CAPACITY;
	if (track->count < TRACK_SAMPLE_CAPACITY) {
		track->count++;
	}
	track->last_sample_ms = packet->received_ms;
	fit_position(track);
}

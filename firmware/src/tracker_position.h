#ifndef MESH_FINDER_TRACKER_POSITION_H
#define MESH_FINDER_TRACKER_POSITION_H

#include "survey.h"

enum { TRACK_SAMPLE_CAPACITY = 24, TRACK_MIN_SAMPLES = 8 };

enum track_fit_status {
	TRACK_COLLECTING, TRACK_GEOMETRY, TRACK_POOR_FIT, TRACK_AMBIGUOUS, TRACK_SOLVED
};

struct track_point {
	float east, north;
};

struct track_sample {
	struct track_point position;
	float rssi;
	uint32_t packet;
};

struct track_position {
	int64_t lat_ndeg, lon_ndeg, last_sample_ms;
	struct track_sample samples[TRACK_SAMPLE_CAPACITY];
	struct track_point estimate;
	float east_scale, error_m, path_loss, reference_dbm, residual_db;
	unsigned int inliers;
	unsigned int count, next;
	enum track_fit_status status;
};

struct track_point track_project(const struct track_position *track, const struct survey_fix *fix);
void track_coordinates(const struct track_position *track, int64_t *lat_ndeg, int64_t *lon_ndeg);
const char *track_fit_status_name(enum track_fit_status status);
void track_record(struct track_position *track, const struct observation *packet);

#endif

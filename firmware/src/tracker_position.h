#ifndef MESH_FINDER_TRACKER_POSITION_H
#define MESH_FINDER_TRACKER_POSITION_H

#include "survey.h"

enum { TRACK_SAMPLE_CAPACITY = 24 };

struct track_point {
	float east, north;
};

struct track_sample {
	struct track_point position;
	float rssi;
};

struct track_position {
	int64_t lat_ndeg, lon_ndeg, last_sample_ms;
	struct track_sample samples[TRACK_SAMPLE_CAPACITY];
	struct track_point estimate;
	float east_scale, error_m;
	unsigned int count, next;
	bool estimated;
};

struct track_point track_project(const struct track_position *track, const struct survey_fix *fix);
void track_record(struct track_position *track, const struct observation *packet);

#endif

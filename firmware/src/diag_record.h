#ifndef MESH_FINDER_DIAG_RECORD_H
#define MESH_FINDER_DIAG_RECORD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "discovery.h"
#include "survey.h"
#include "tracker_position.h"

enum {
	DIAG_MAX_SATELLITES = 128,
	DIAG_MAX_RECORD_SIZE = 1024,
};

enum diag_record_kind {
	DIAG_RECORD_PERIODIC = 1,
	DIAG_RECORD_TRACKER = 2,
};

enum diag_event_code {
	DIAG_EVENT_NONE = 0,
	DIAG_EVENT_START = 1,
	DIAG_EVENT_STOP = 2,
	DIAG_EVENT_REPLY = 3,
};

struct diag_satellite {
	uint16_t system;
	uint8_t prn;
	uint8_t snr;
	uint8_t elevation;
	uint16_t azimuth;
	uint8_t is_tracked;
	uint8_t is_corrected;
	uint8_t has_signal;
};

struct diag_tracker_snapshot {
	bool enabled;
	uint8_t status;
	uint8_t count;
	uint8_t next;
	uint16_t inliers;
	uint32_t replies;
	uint32_t sent;
	uint8_t key[MESHCORE_KEY_BYTES];
	int64_t lat_ndeg;
	int64_t lon_ndeg;
	int64_t last_sample_ms;
	float estimate_east;
	float estimate_north;
	float east_scale;
	float error_m;
	float path_loss;
	float reference_dbm;
	float residual_db;
	bool map_fix;
	bool map_estimate;
	bool map_relative_known;
	int32_t map_distance;
	int32_t map_bearing;
	int32_t map_relative;
	int32_t map_east;
	int32_t map_north;
	size_t sample_count;
	uint32_t samples[TRACK_SAMPLE_CAPACITY];
};

struct diag_snapshot {
	int64_t t_ms;
	uint8_t fix_state;
	struct survey_fix fix;
	bool cog_valid;
	uint32_t updates;
	uint32_t rx;
	uint32_t tagged;
	uint32_t stored;
	uint16_t used;
	uint16_t visible;
	uint16_t signal_rows;
	uint16_t measured;
	uint8_t peak_cn0;
	uint8_t boot_peak_cn0;
	int32_t last_signal_age_ms;
	int64_t ttff_ms;
	int64_t fix_age_ms;
	int16_t battery_mv;
	uint16_t nodes;
	uint32_t storage_errors;
	int32_t console_drops;
	int32_t advert_drops;
	uint32_t rejected_adverts;
	int32_t ble_drops;
	int32_t command_drops;
	uint32_t diag_errors;
	struct diag_tracker_snapshot tracker;
};

struct diag_record_view {
	uint64_t id;
	uint64_t boot;
	uint8_t kind;
	uint8_t event;
	uint8_t satellite_count;
	struct diag_snapshot snapshot;
	struct diag_satellite satellites[DIAG_MAX_SATELLITES];
};

size_t diag_record_pack(uint8_t *buffer, size_t capacity,
			const struct diag_record_view *record);
bool diag_record_unpack(const uint8_t *buffer, size_t length,
			struct diag_record_view *record);
bool diag_record_valid(const uint8_t *buffer, size_t length, uint64_t *id);

#endif

#ifndef MESH_FINDER_SURVEY_H
#define MESH_FINDER_SURVEY_H

#include <stdbool.h>
#include <stdint.h>

enum fix_state {
	FIX_WAITING,
	FIX_UNAVAILABLE,
	FIX_STALE,
	FIX_FRESH,
};

struct survey_fix {
	int64_t acquired_ms;
	int64_t latitude_ndeg;
	int64_t longitude_ndeg;
	uint32_t utc_ms_of_day;
	uint32_t hdop_milli;
	int32_t altitude_mm;
	int32_t geoid_mm;
	uint32_t speed_mm_s;
	uint32_t bearing_mdeg;
	uint16_t satellites;
	uint8_t status;
	uint8_t quality;
	uint8_t utc_day;
	uint8_t utc_month;
	uint8_t utc_year;
	bool valid;
};

struct observation {
	uint32_t number;
	int64_t received_ms;
	uint16_t bytes;
	int16_t rssi_dbm;
	int8_t snr_db;
	bool tagged;
	struct survey_fix fix;
};

struct survey_state {
	uint32_t gnss_updates;
	uint32_t tagged_packets;
	int64_t first_fix_ms;
	struct survey_fix latest_fix;
	struct observation latest_packet;
};

enum fix_state survey_fix_state(const struct survey_state *state, int64_t at_ms);
void survey_update_fix(struct survey_state *state, const struct survey_fix *fix);
struct observation survey_observe(struct survey_state *state, int64_t received_ms,
				  uint16_t bytes, int16_t rssi_dbm, int8_t snr_db);

#endif

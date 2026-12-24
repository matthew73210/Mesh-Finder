#ifndef MESH_FINDER_SATELLITES_H
#define MESH_FINDER_SATELLITES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum satellite_constellation { SAT_GPS, SAT_GLO, SAT_GAL, SAT_BDS, SAT_QZSS, SAT_NAVIC, SAT_SBAS };
enum {
	SATELLITE_TALKERS = 6,
	SATELLITE_CAPACITY = 128,
	SATELLITE_SIGNAL_UNKNOWN = UINT8_MAX,
	SATELLITE_ELEVATION_UNKNOWN = UINT8_MAX,
	SATELLITE_AZIMUTH_UNKNOWN = UINT16_MAX,
	SATELLITE_CN0_UNKNOWN = UINT8_MAX
};

struct satellite_signal {
	uint16_t azimuth;
	uint8_t talker;
	uint8_t system;
	uint8_t id;
	uint8_t signal;
	uint8_t elevation;
	uint8_t cn0;
};

struct satellite_summary {
	size_t visible;
	size_t measured_signals;
	uint8_t peak_cn0;
};

int satellite_talker(const char *nmea_header);
bool satellites_record_gsv(const char *const *fields, size_t count);
size_t satellites_snapshot(struct satellite_signal rows[SATELLITE_CAPACITY],
			   struct satellite_summary *summary);
const char *satellite_system(enum satellite_constellation system);
const char *satellite_talker_name(uint8_t talker);

#endif

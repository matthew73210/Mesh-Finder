#ifndef MESH_FINDER_SATELLITES_H
#define MESH_FINDER_SATELLITES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <zephyr/drivers/gnss.h>

enum { SATELLITE_CAPACITY = 128 };

struct satellite_summary {
	size_t visible, measured_signals;
	uint8_t peak_cn0, boot_peak_cn0;
	uint32_t last_signal_ms;
};

size_t satellites_snapshot(struct gnss_satellite rows[SATELLITE_CAPACITY],
			   struct satellite_summary *summary);
size_t satellites_received(struct gnss_satellite rows[SATELLITE_CAPACITY],
			   struct satellite_summary *summary);
bool satellite_has_signal(const struct gnss_satellite *row);
const char *satellite_system(enum gnss_system system);

#endif

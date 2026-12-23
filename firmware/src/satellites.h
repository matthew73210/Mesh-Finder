#ifndef MESH_FINDER_SATELLITES_H
#define MESH_FINDER_SATELLITES_H

#include <zephyr/drivers/gnss.h>

enum { SATELLITE_CAPACITY = 64 };

size_t satellites_snapshot(struct gnss_satellite rows[SATELLITE_CAPACITY]);
const char *satellite_system(enum gnss_system system);

#endif

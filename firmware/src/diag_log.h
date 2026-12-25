#ifndef MESH_FINDER_DIAG_LOG_H
#define MESH_FINDER_DIAG_LOG_H

#include <stddef.h>
#include <stdint.h>

#include "diag_record.h"

enum { DIAG_PAGE_SIZE = 2 };

int diag_log_open(void);
int diag_log_clear(void);
int diag_log_append_periodic(const struct diag_snapshot *snapshot,
			     const struct diag_satellite *satellites, size_t satellite_count);
int diag_log_append_tracker(const struct diag_snapshot *snapshot, uint8_t event);
int diag_log_read(uint64_t after, struct diag_record_view records[DIAG_PAGE_SIZE],
		  size_t *count);
size_t diag_log_count(void);
uint64_t diag_log_last_id(void);

#endif

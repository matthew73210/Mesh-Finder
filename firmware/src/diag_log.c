#include "diag_log.h"

#include <errno.h>
#include <string.h>

#include <zephyr/fs/fcb.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/util.h>

/* 80 sectors of 4 KiB in the 320 KiB diagnostic partition. */
enum { DIAG_MAX_SECTORS = 80 };

static struct flash_sector sectors[DIAG_MAX_SECTORS];
static struct fcb log_store = {
	.f_magic = 0x4d464c32,
	.f_version = 1,
	.f_sectors = sectors,
};
static size_t stored;
static uint64_t last_id;
static uint64_t boot_id;
static bool ready;

static int count_record(struct fcb_entry_ctx *entry, void *unused)
{
	ARG_UNUSED(unused);
	uint8_t buffer[DIAG_MAX_RECORD_SIZE];
	uint64_t id;

	if (entry->loc.fe_data_len == 0 || entry->loc.fe_data_len > sizeof(buffer)) {
		return 0;
	}
	const int rc = flash_area_read(entry->fap, FCB_ENTRY_FA_DATA_OFF(entry->loc),
				       buffer, entry->loc.fe_data_len);

	if (rc == 0 && diag_record_valid(buffer, entry->loc.fe_data_len, &id)) {
		last_id = MAX(last_id, id);
		stored++;
	}
	return rc;
}

int diag_log_open(void)
{
	uint32_t count = ARRAY_SIZE(sectors);
	const int area = PARTITION_ID(diag_partition);
	int rc = flash_area_get_sectors(area, &count, sectors);

	stored = 0;
	last_id = 0;
	if (rc == 0) {
		log_store.f_sector_cnt = count;
		rc = fcb_init(area, &log_store);
		if (rc == -ENOMSG) {
			/* The diagnostic partition was cut from the old application area. */
			rc = flash_area_erase(log_store.fap, 0, log_store.fap->fa_size);
			if (rc == 0) {
				rc = fcb_init(area, &log_store);
			}
		}
	}
	if (rc == 0) {
		rc = fcb_walk(&log_store, NULL, count_record, NULL);
	}
	if (rc == 0) {
		boot_id = last_id + 1;
	}
	ready = rc == 0;
	return rc;
}

int diag_log_clear(void)
{
	if (!ready) {
		return -ENODEV;
	}
	const int rc = flash_area_erase(log_store.fap, 0, log_store.fap->fa_size);

	if (rc != 0) {
		return rc;
	}
	return diag_log_open();
}

static int append_view(struct diag_record_view *record)
{
	if (!ready) {
		return -ENODEV;
	}
	static uint8_t buffer[DIAG_MAX_RECORD_SIZE];
	struct fcb_entry entry;

	record->id = last_id + 1;
	record->boot = boot_id;
	size_t length = diag_record_pack(buffer, sizeof(buffer), record);

	if (length == 0) {
		return -EINVAL;
	}
	int rc = fcb_append(&log_store, length, &entry);

	if (rc == -ENOSPC) {
		rc = fcb_rotate(&log_store);
		if (rc == 0) {
			stored = 0;
			rc = fcb_walk(&log_store, NULL, count_record, NULL);
		}
		if (rc == 0) {
			record->id = last_id + 1;
			record->boot = boot_id;
			length = diag_record_pack(buffer, sizeof(buffer), record);
			if (length == 0) {
				return -EINVAL;
			}
			rc = fcb_append(&log_store, length, &entry);
		}
	}
	if (rc != 0) {
		return rc;
	}
	/* Keep IDs unique if a flash write times out after programming. */
	last_id = record->id;
	rc = flash_area_write(log_store.fap, FCB_ENTRY_FA_DATA_OFF(entry), buffer, length);
	if (rc == 0) {
		rc = fcb_append_finish(&log_store, &entry);
	}
	if (rc == 0) {
		stored++;
	}
	return rc;
}

int diag_log_append_periodic(const struct diag_snapshot *snapshot,
			     const struct diag_satellite *satellites, size_t satellite_count)
{
	if (satellite_count > DIAG_MAX_SATELLITES || snapshot == NULL) {
		return -EINVAL;
	}
	static struct diag_record_view record;

	memset(&record, 0, sizeof(record));
	record.kind = DIAG_RECORD_PERIODIC;
	record.event = DIAG_EVENT_NONE;
	record.satellite_count = (uint8_t)satellite_count;
	record.snapshot = *snapshot;
	/* Samples and the target key are stored in tracker event records. */
	record.snapshot.tracker.sample_count = 0;
	memset(record.snapshot.tracker.samples, 0, sizeof(record.snapshot.tracker.samples));
	if (satellite_count > 0) {
		if (satellites == NULL) {
			return -EINVAL;
		}
		memcpy(record.satellites, satellites, satellite_count * sizeof(satellites[0]));
	}
	return append_view(&record);
}

int diag_log_append_tracker(const struct diag_snapshot *snapshot, uint8_t event)
{
	if (snapshot == NULL || snapshot->tracker.sample_count > TRACK_SAMPLE_CAPACITY) {
		return -EINVAL;
	}
	static struct diag_record_view record;

	memset(&record, 0, sizeof(record));
	record.kind = DIAG_RECORD_TRACKER;
	record.event = event;
	record.snapshot = *snapshot;
	return append_view(&record);
}

struct diag_query {
	uint64_t after;
	struct diag_record_view *records;
	size_t count;
};

static int read_record(struct fcb_entry_ctx *entry, void *arg)
{
	struct diag_query *query = arg;
	uint8_t buffer[DIAG_MAX_RECORD_SIZE];
	uint64_t id;

	if (entry->loc.fe_data_len == 0 || entry->loc.fe_data_len > sizeof(buffer)) {
		return 0;
	}
	const int rc = flash_area_read(entry->fap, FCB_ENTRY_FA_DATA_OFF(entry->loc),
				       buffer, entry->loc.fe_data_len);

	if (rc != 0) {
		return rc;
	}
	if (diag_record_valid(buffer, entry->loc.fe_data_len, &id) && id > query->after) {
		if (query->count >= DIAG_PAGE_SIZE ||
		    !diag_record_unpack(buffer, entry->loc.fe_data_len,
					&query->records[query->count])) {
			return -EINVAL;
		}
		query->count++;
		return query->count == DIAG_PAGE_SIZE ? 1 : 0;
	}
	return 0;
}

int diag_log_read(uint64_t after, struct diag_record_view records[DIAG_PAGE_SIZE],
		  size_t *count)
{
	*count = 0;
	if (!ready) {
		return -ENODEV;
	}
	struct diag_query query = {.after = after, .records = records};
	const int rc = fcb_walk(&log_store, NULL, read_record, &query);

	*count = query.count;
	return rc < 0 ? rc : 0;
}

size_t diag_log_count(void)
{
	return stored;
}

uint64_t diag_log_last_id(void)
{
	return last_id;
}

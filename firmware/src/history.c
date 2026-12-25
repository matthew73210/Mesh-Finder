#include "history.h"

#include <errno.h>
#include <string.h>

#include <zephyr/fs/fcb.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/util.h>

/* Version 1 uses explicit little-endian fields and no compiler padding. */
struct history_disk {
	uint8_t id[8], boot[8], rx_ms[8];
	uint8_t packet[4], bytes[2], rssi[2], snr, tagged, kind, path, hops, remote_snr;
	uint8_t key[MESHCORE_KEY_BYTES];
	uint8_t latitude[8], longitude[8], altitude[4], utc[4], hdop[4], age[2], satellites[2];
	uint8_t status, quality, day, month, year;
	uint8_t reserved[1];
	uint8_t crc[4];
};

BUILD_ASSERT(sizeof(struct history_disk) % 4 == 0);

static struct flash_sector sectors[16];
static struct fcb log_store = {
	.f_magic = 0x4d464c31,
	.f_version = 1,
	.f_sectors = sectors,
};
static size_t stored;
static uint64_t last_id;
static uint64_t boot_id;
static bool ready;

static void pack_record(struct history_disk *record, const struct observation *packet,
			const struct evidence *evidence)
{
	memset(record, 0, sizeof(*record));
	sys_put_le64(last_id + 1, record->id);
	sys_put_le64(boot_id, record->boot);
	sys_put_le64((uint64_t)packet->received_ms, record->rx_ms);
	sys_put_le32(packet->number, record->packet);
	sys_put_le16(packet->bytes, record->bytes);
	sys_put_le16((uint16_t)packet->rssi_dbm, record->rssi);
	record->snr = (uint8_t)packet->snr_db;
	record->kind = evidence->kind;
	record->path = evidence->path;
	record->hops = evidence->hops;
	record->remote_snr = (uint8_t)evidence->remote_snr_qdb;
	memcpy(record->key, evidence->key, sizeof(record->key));
	if (packet->tagged) {
		record->tagged = 1;
		sys_put_le64((uint64_t)packet->fix.latitude_ndeg, record->latitude);
		sys_put_le64((uint64_t)packet->fix.longitude_ndeg, record->longitude);
		sys_put_le32((uint32_t)packet->fix.altitude_mm, record->altitude);
		sys_put_le32(packet->fix.utc_ms_of_day, record->utc);
		sys_put_le32(packet->fix.hdop_milli, record->hdop);
		sys_put_le16((uint16_t)(packet->received_ms - packet->fix.acquired_ms), record->age);
		sys_put_le16(packet->fix.satellites, record->satellites);
		record->status = packet->fix.status;
		record->quality = packet->fix.quality;
		record->day = packet->fix.utc_day;
		record->month = packet->fix.utc_month;
		record->year = packet->fix.utc_year;
	}
	sys_put_le32(crc32_ieee((const uint8_t *)record, offsetof(struct history_disk, crc)),
		     record->crc);
}

static bool record_valid(const struct history_disk *disk)
{
	return sys_get_le64(disk->id) != 0 &&
	       sys_get_le32(disk->crc) ==
		       crc32_ieee((const uint8_t *)disk, offsetof(struct history_disk, crc));
}

static void unpack_record(const struct history_disk *disk, struct history_record *record)
{
	struct observation *packet = &record->packet;

	memset(record, 0, sizeof(*record));
	record->id = sys_get_le64(disk->id);
	record->boot = sys_get_le64(disk->boot);
	packet->received_ms = (int64_t)sys_get_le64(disk->rx_ms);
	packet->number = sys_get_le32(disk->packet);
	packet->bytes = sys_get_le16(disk->bytes);
	packet->rssi_dbm = (int16_t)sys_get_le16(disk->rssi);
	packet->snr_db = (int8_t)disk->snr;
	packet->tagged = disk->tagged != 0;
	packet->fix.latitude_ndeg = (int64_t)sys_get_le64(disk->latitude);
	packet->fix.longitude_ndeg = (int64_t)sys_get_le64(disk->longitude);
	packet->fix.altitude_mm = (int32_t)sys_get_le32(disk->altitude);
	packet->fix.acquired_ms = packet->received_ms - sys_get_le16(disk->age);
	packet->fix.utc_ms_of_day = sys_get_le32(disk->utc);
	packet->fix.hdop_milli = sys_get_le32(disk->hdop);
	packet->fix.satellites = sys_get_le16(disk->satellites);
	packet->fix.status = disk->status;
	packet->fix.quality = disk->quality;
	packet->fix.utc_day = disk->day;
	packet->fix.utc_month = disk->month;
	packet->fix.utc_year = disk->year;
	packet->fix.valid = packet->tagged;
	record->evidence.kind = disk->kind;
	record->evidence.path = disk->path;
	record->evidence.hops = disk->hops;
	record->evidence.remote_snr_qdb = (int8_t)disk->remote_snr;
	memcpy(record->evidence.key, disk->key, sizeof(disk->key));
}

static int count_record(struct fcb_entry_ctx *entry, void *unused)
{
	ARG_UNUSED(unused);
	struct history_disk disk;

	if (entry->loc.fe_data_len != sizeof(struct history_disk)) {
		return -EINVAL;
	}
	int rc = flash_area_read(entry->fap, FCB_ENTRY_FA_DATA_OFF(entry->loc), &disk, sizeof(disk));

	if (rc == 0 && record_valid(&disk)) {
		last_id = MAX(last_id, sys_get_le64(disk.id));
		stored++;
	}
	return rc;
}

int history_open(void)
{
	uint32_t count = ARRAY_SIZE(sectors);
	const int area = PARTITION_ID(survey_partition);

	stored = 0;
	last_id = 0;
	int rc = flash_area_get_sectors(area, &count, sectors);

	if (rc == 0) {
		log_store.f_sector_cnt = count;
		rc = fcb_init(area, &log_store);
	}
	if (rc == 0) {
		rc = fcb_walk(&log_store, NULL, count_record, NULL);
	}
	boot_id = last_id + 1;
	ready = rc == 0;
	return rc;
}

int history_clear(void)
{
	if (!ready) {
		return -ENODEV;
	}
	const int rc = flash_area_erase(log_store.fap, 0, log_store.fap->fa_size);

	if (rc != 0) {
		return rc;
	}
	return history_open();
}

int history_append(const struct observation *packet, const struct evidence *evidence)
{
	if (!ready) {
		return -ENODEV;
	}
	struct fcb_entry entry;
	struct history_disk record;
	int rc = fcb_append(&log_store, sizeof(record), &entry);

	if (rc == -ENOSPC) {
		rc = fcb_rotate(&log_store);
		if (rc == 0) {
			stored = 0;
			rc = fcb_walk(&log_store, NULL, count_record, NULL);
		}
		if (rc == 0) {
			rc = fcb_append(&log_store, sizeof(record), &entry);
		}
	}
	if (rc != 0) {
		return rc;
	}
	pack_record(&record, packet, evidence);
	/* A timed-out flash write may still have reached the device. */
	last_id++;
	rc = flash_area_write(log_store.fap, FCB_ENTRY_FA_DATA_OFF(entry), &record, sizeof(record));
	if (rc == 0) {
		rc = fcb_append_finish(&log_store, &entry);
	}
	if (rc == 0) {
		stored++;
	}
	return rc;
}

struct history_query {
	uint64_t after;
	struct history_record *records;
	size_t count;
};

static int read_record(struct fcb_entry_ctx *entry, void *arg)
{
	struct history_query *query = arg;
	struct history_disk disk;

	if (entry->loc.fe_data_len != sizeof(disk)) {
		return -EINVAL;
	}
	int rc = flash_area_read(entry->fap, FCB_ENTRY_FA_DATA_OFF(entry->loc), &disk, sizeof(disk));

	if (rc == 0 && record_valid(&disk) && sys_get_le64(disk.id) > query->after) {
		unpack_record(&disk, &query->records[query->count++]);
		return query->count == HISTORY_PAGE_SIZE ? 1 : 0;
	}
	return rc;
}

int history_read(uint64_t after, struct history_record records[HISTORY_PAGE_SIZE], size_t *count)
{
	*count = 0;
	if (!ready) {
		return -ENODEV;
	}
	struct history_query query = {.after = after, .records = records};
	const int rc = fcb_walk(&log_store, NULL, read_record, &query);

	*count = query.count;
	return rc < 0 ? rc : 0;
}

size_t history_count(void)
{
	return stored;
}

uint64_t history_last_id(void)
{
	return last_id;
}

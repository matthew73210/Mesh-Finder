#include "diag_record.h"

#include <string.h>

/* Record layout, all fields little-endian:
 *   header: id[8], boot[8], t_ms[4], kind, satellites, samples, event
 *   GNSS snapshot: fixed fields, 125 bytes
 *   tracker snapshot: fixed fields, 86 bytes
 *   periodic: satellite_count * 5 bytes
 *   tracker event: target key[32], sample_count * 4 bytes
 *   zero padding to a 4-byte boundary
 *   crc32[4] over all preceding bytes
 * The nRF flash driver rejects writes whose length is not a multiple of 4.
 */
enum {
	HEADER_BYTES = 24,
	GNSS_BYTES = 125,
	TRACKER_BYTES = 86,
	SATELLITE_BYTES = 5,
	WRITE_ALIGN = 4,
	CRC_BYTES = 4,
	FIXED_BYTES = HEADER_BYTES + GNSS_BYTES + TRACKER_BYTES + CRC_BYTES,
};

static uint32_t crc32_ieee_portable(const uint8_t *data, size_t length)
{
	uint32_t crc = 0xFFFFFFFFu;

	for (size_t i = 0; i < length; i++) {
		crc ^= data[i];
		for (int bit = 0; bit < 8; bit++) {
			crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
		}
	}
	return crc ^ 0xFFFFFFFFu;
}

static uint8_t system_code(uint16_t system)
{
	switch (system) {
	case 1u << 0: return 0;  /* GPS */
	case 1u << 1: return 1;  /* GLONASS */
	case 1u << 2: return 2;  /* Galileo */
	case 1u << 3: return 3;  /* BeiDou */
	case 1u << 4: return 4;  /* QZSS */
	case 1u << 5: return 5;  /* IRNSS */
	case 1u << 6: return 6;  /* SBAS */
	case 1u << 7: return 7;  /* IMES */
	case 1u << 8: return 8;  /* GPS L5 */
	case 1u << 9: return 9;  /* Galileo L5 */
	case 1u << 10: return 10; /* QZSS L5 */
	case 1u << 11: return 11; /* BeiDou B1C */
	case 1u << 12: return 12; /* BeiDou B2a */
	case 1u << 13: return 13; /* QZSS L1S */
	default: return 15;
	}
}

static uint16_t system_from_code(uint8_t code)
{
	return code < 14 ? (uint16_t)(1u << code) : 0;
}

struct writer {
	uint8_t *buffer;
	size_t capacity;
	size_t pos;
	bool ok;
};

struct reader {
	const uint8_t *buffer;
	size_t length;
	size_t pos;
	bool ok;
};

static void put_u8(struct writer *w, uint8_t value)
{
	if (w->pos >= w->capacity) {
		w->ok = false;
		return;
	}
	w->buffer[w->pos++] = value;
}

static void put_u16(struct writer *w, uint16_t value)
{
	put_u8(w, (uint8_t)value);
	put_u8(w, (uint8_t)(value >> 8));
}

static void put_u32(struct writer *w, uint32_t value)
{
	put_u16(w, (uint16_t)value);
	put_u16(w, (uint16_t)(value >> 16));
}

static void put_u64(struct writer *w, uint64_t value)
{
	put_u32(w, (uint32_t)value);
	put_u32(w, (uint32_t)(value >> 32));
}

static void put_bytes(struct writer *w, const uint8_t *bytes, size_t count)
{
	if (count > w->capacity - w->pos) {
		w->ok = false;
		return;
	}
	memcpy(w->buffer + w->pos, bytes, count);
	w->pos += count;
}

static void put_f32(struct writer *w, float value)
{
	uint32_t bits = 0;

	memcpy(&bits, &value, sizeof(bits));
	put_u32(w, bits);
}

static uint8_t get_u8(struct reader *r)
{
	if (!r->ok || r->pos >= r->length) {
		r->ok = false;
		return 0;
	}
	return r->buffer[r->pos++];
}

static uint16_t get_u16(struct reader *r)
{
	uint16_t low = get_u8(r);
	uint16_t high = get_u8(r);

	return (uint16_t)(low | ((uint16_t)high << 8));
}

static uint32_t get_u32(struct reader *r)
{
	uint32_t low = get_u16(r);
	uint32_t high = get_u16(r);

	return low | (high << 16);
}

static uint64_t get_u64(struct reader *r)
{
	uint64_t low = get_u32(r);
	uint64_t high = get_u32(r);

	return low | (high << 32);
}

static void get_bytes(struct reader *r, uint8_t *bytes, size_t count)
{
	if (!r->ok || count > r->length - r->pos) {
		r->ok = false;
		memset(bytes, 0, count);
		return;
	}
	memcpy(bytes, r->buffer + r->pos, count);
	r->pos += count;
}

static float get_f32(struct reader *r)
{
	uint32_t bits = get_u32(r);
	float value = 0;

	memcpy(&value, &bits, sizeof(value));
	return value;
}

static size_t record_length(uint8_t kind, uint8_t satellites, uint8_t samples)
{
	size_t raw;

	if (kind == DIAG_RECORD_PERIODIC) {
		raw = FIXED_BYTES + (size_t)satellites * SATELLITE_BYTES;
	} else if (kind == DIAG_RECORD_TRACKER) {
		raw = FIXED_BYTES + MESHCORE_KEY_BYTES + (size_t)samples * 4;
	} else {
		return 0;
	}
	return (raw + WRITE_ALIGN - 1U) & ~(size_t)(WRITE_ALIGN - 1U);
}

size_t diag_record_pack(uint8_t *buffer, size_t capacity,
			const struct diag_record_view *record)
{
	const struct diag_snapshot *s = &record->snapshot;
	const struct diag_tracker_snapshot *t = &s->tracker;
	const uint8_t satellites = record->kind == DIAG_RECORD_PERIODIC ?
		record->satellite_count : 0;
	const uint8_t samples = record->kind == DIAG_RECORD_TRACKER ?
		(uint8_t)t->sample_count : 0;
	const size_t expected = record_length(record->kind, satellites, samples);

	if (expected == 0 || expected > capacity || capacity > DIAG_MAX_RECORD_SIZE ||
	    record->satellite_count > DIAG_MAX_SATELLITES ||
	    t->sample_count > TRACK_SAMPLE_CAPACITY) {
		return 0;
	}
	if (record->kind == DIAG_RECORD_TRACKER && record->satellite_count != 0) {
		return 0;
	}
	if (record->kind == DIAG_RECORD_PERIODIC && t->sample_count != 0) {
		return 0;
	}
	struct writer w = {.buffer = buffer, .capacity = capacity, .ok = true};
	const uint32_t t_ms = s->t_ms > 0 ? (uint32_t)s->t_ms : 0;

	put_u64(&w, record->id);
	put_u64(&w, record->boot);
	put_u32(&w, t_ms);
	put_u8(&w, record->kind);
	put_u8(&w, satellites);
	put_u8(&w, samples);
	put_u8(&w, record->event);

	/* GNSS snapshot, 125 bytes. */
	put_u8(&w, s->fix_state);
	put_u8(&w, s->fix.status);
	put_u8(&w, s->fix.quality);
	put_u8(&w, (uint8_t)((s->fix.valid ? 1u : 0u) |
			     (s->cog_valid ? 2u : 0u) |
			     (s->fix.utc_day != 0 ? 4u : 0u)));
	put_u32(&w, s->updates);
	put_u32(&w, s->rx);
	put_u32(&w, s->tagged);
	put_u32(&w, s->stored);
	put_u16(&w, s->used);
	put_u16(&w, s->visible);
	put_u16(&w, s->signal_rows);
	put_u16(&w, s->measured);
	put_u8(&w, s->peak_cn0);
	put_u8(&w, s->boot_peak_cn0);
	put_u32(&w, (uint32_t)s->last_signal_age_ms);
	put_u32(&w, s->fix.hdop_milli);
	put_u64(&w, (uint64_t)s->ttff_ms);
	put_u64(&w, (uint64_t)s->fix_age_ms);
	put_u64(&w, (uint64_t)s->fix.latitude_ndeg);
	put_u64(&w, (uint64_t)s->fix.longitude_ndeg);
	put_u32(&w, (uint32_t)s->fix.altitude_mm);
	put_u32(&w, (uint32_t)s->fix.geoid_mm);
	put_u32(&w, s->fix.speed_mm_s);
	put_u32(&w, s->fix.bearing_mdeg);
	put_u32(&w, s->fix.utc_ms_of_day);
	put_u8(&w, s->fix.utc_year);
	put_u8(&w, s->fix.utc_month);
	put_u8(&w, s->fix.utc_day);
	put_u16(&w, (uint16_t)s->battery_mv);
	put_u16(&w, s->nodes);
	put_u32(&w, s->storage_errors);
	put_u32(&w, (uint32_t)s->console_drops);
	put_u32(&w, (uint32_t)s->advert_drops);
	put_u32(&w, s->rejected_adverts);
	put_u32(&w, (uint32_t)s->ble_drops);
	put_u32(&w, (uint32_t)s->command_drops);
	put_u32(&w, s->diag_errors);

	/* Tracker snapshot, 90 bytes. */
	put_u8(&w, (uint8_t)((t->enabled ? 1u : 0u) |
			     (t->map_fix ? 2u : 0u) |
			     (t->map_estimate ? 4u : 0u) |
			     (t->map_relative_known ? 8u : 0u)));
	put_u8(&w, t->status);
	put_u8(&w, t->count);
	put_u8(&w, t->next);
	put_u16(&w, t->inliers);
	put_u32(&w, t->replies);
	put_u32(&w, t->sent);
	put_u64(&w, (uint64_t)t->lat_ndeg);
	put_u64(&w, (uint64_t)t->lon_ndeg);
	put_u64(&w, (uint64_t)t->last_sample_ms);
	put_f32(&w, t->estimate_east);
	put_f32(&w, t->estimate_north);
	put_f32(&w, t->east_scale);
	put_f32(&w, t->error_m);
	put_f32(&w, t->path_loss);
	put_f32(&w, t->reference_dbm);
	put_f32(&w, t->residual_db);
	put_u32(&w, (uint32_t)t->map_distance);
	put_u32(&w, (uint32_t)t->map_bearing);
	put_u32(&w, (uint32_t)t->map_relative);
	put_u32(&w, (uint32_t)t->map_east);
	put_u32(&w, (uint32_t)t->map_north);

	if (record->kind == DIAG_RECORD_TRACKER) {
		put_bytes(&w, t->key, MESHCORE_KEY_BYTES);
		for (size_t i = 0; i < t->sample_count; i++) {
			put_u32(&w, t->samples[i]);
		}
	} else {
		for (size_t i = 0; i < satellites; i++) {
			const struct diag_satellite *sat = &record->satellites[i];
			const uint8_t code = system_code(sat->system);
			const uint8_t flags = (uint8_t)((code & 0x0Fu) |
				(sat->is_tracked ? 0x10u : 0u) |
				(sat->is_corrected ? 0x20u : 0u) |
				(sat->has_signal ? 0x40u : 0u));

			put_u8(&w, flags);
			put_u8(&w, sat->prn);
			put_u8(&w, sat->snr);
			put_u8(&w, (uint8_t)((sat->elevation & 0x7Fu) |
					     (((sat->azimuth >> 8) & 0x01u) << 7)));
			put_u8(&w, (uint8_t)(sat->azimuth & 0xFFu));
		}
	}
	while (w.pos < expected - CRC_BYTES) {
		put_u8(&w, 0);
	}
	if (!w.ok || w.pos != expected - CRC_BYTES) {
		return 0;
	}
	const uint32_t crc = crc32_ieee_portable(buffer, w.pos);

	put_u32(&w, crc);
	return w.ok && w.pos == expected ? expected : 0;
}

bool diag_record_valid(const uint8_t *buffer, size_t length, uint64_t *id)
{
	if (buffer == NULL || length < FIXED_BYTES || length > DIAG_MAX_RECORD_SIZE) {
		return false;
	}
	const uint32_t stored = (uint32_t)buffer[length - 4] |
		((uint32_t)buffer[length - 3] << 8) |
		((uint32_t)buffer[length - 2] << 16) |
		((uint32_t)buffer[length - 1] << 24);

	if (stored != crc32_ieee_portable(buffer, length - CRC_BYTES)) {
		return false;
	}
	const uint8_t kind = buffer[20];
	const uint8_t satellites = buffer[21];
	const uint8_t samples = buffer[22];

	if (length != record_length(kind, satellites, samples)) {
		return false;
	}
	if (kind == DIAG_RECORD_PERIODIC && satellites > DIAG_MAX_SATELLITES) {
		return false;
	}
	if (kind == DIAG_RECORD_TRACKER && samples > TRACK_SAMPLE_CAPACITY) {
		return false;
	}
	if (id != NULL) {
		uint64_t value = 0;

		for (int i = 7; i >= 0; i--) {
			value = (value << 8) | buffer[i];
		}
		*id = value;
	}
	return true;
}

bool diag_record_unpack(const uint8_t *buffer, size_t length,
			struct diag_record_view *record)
{
	if (record == NULL || !diag_record_valid(buffer, length, NULL)) {
		return false;
	}
	memset(record, 0, sizeof(*record));
	struct reader r = {.buffer = buffer, .length = length, .ok = true};
	struct diag_snapshot *s = &record->snapshot;
	struct diag_tracker_snapshot *t = &s->tracker;

	record->id = get_u64(&r);
	record->boot = get_u64(&r);
	s->t_ms = (int64_t)get_u32(&r);
	record->kind = get_u8(&r);
	record->satellite_count = get_u8(&r);
	const uint8_t samples = get_u8(&r);
	record->event = get_u8(&r);

	s->fix_state = get_u8(&r);
	s->fix.status = get_u8(&r);
	s->fix.quality = get_u8(&r);
	const uint8_t gnss_flags = get_u8(&r);

	s->fix.valid = (gnss_flags & 1u) != 0;
	s->cog_valid = (gnss_flags & 2u) != 0;
	s->updates = get_u32(&r);
	s->rx = get_u32(&r);
	s->tagged = get_u32(&r);
	s->stored = get_u32(&r);
	s->used = get_u16(&r);
	s->visible = get_u16(&r);
	s->signal_rows = get_u16(&r);
	s->measured = get_u16(&r);
	s->peak_cn0 = get_u8(&r);
	s->boot_peak_cn0 = get_u8(&r);
	s->last_signal_age_ms = (int32_t)get_u32(&r);
	s->fix.hdop_milli = get_u32(&r);
	s->ttff_ms = (int64_t)get_u64(&r);
	s->fix_age_ms = (int64_t)get_u64(&r);
	s->fix.latitude_ndeg = (int64_t)get_u64(&r);
	s->fix.longitude_ndeg = (int64_t)get_u64(&r);
	s->fix.altitude_mm = (int32_t)get_u32(&r);
	s->fix.geoid_mm = (int32_t)get_u32(&r);
	s->fix.speed_mm_s = get_u32(&r);
	s->fix.bearing_mdeg = get_u32(&r);
	s->fix.utc_ms_of_day = get_u32(&r);
	s->fix.utc_year = get_u8(&r);
	s->fix.utc_month = get_u8(&r);
	s->fix.utc_day = get_u8(&r);
	s->battery_mv = (int16_t)get_u16(&r);
	s->nodes = get_u16(&r);
	s->storage_errors = get_u32(&r);
	s->console_drops = (int32_t)get_u32(&r);
	s->advert_drops = (int32_t)get_u32(&r);
	s->rejected_adverts = get_u32(&r);
	s->ble_drops = (int32_t)get_u32(&r);
	s->command_drops = (int32_t)get_u32(&r);
	s->diag_errors = get_u32(&r);

	const uint8_t tracker_flags = get_u8(&r);

	t->enabled = (tracker_flags & 1u) != 0;
	t->map_fix = (tracker_flags & 2u) != 0;
	t->map_estimate = (tracker_flags & 4u) != 0;
	t->map_relative_known = (tracker_flags & 8u) != 0;
	t->status = get_u8(&r);
	t->count = get_u8(&r);
	t->next = get_u8(&r);
	t->inliers = get_u16(&r);
	t->replies = get_u32(&r);
	t->sent = get_u32(&r);
	t->lat_ndeg = (int64_t)get_u64(&r);
	t->lon_ndeg = (int64_t)get_u64(&r);
	t->last_sample_ms = (int64_t)get_u64(&r);
	t->estimate_east = get_f32(&r);
	t->estimate_north = get_f32(&r);
	t->east_scale = get_f32(&r);
	t->error_m = get_f32(&r);
	t->path_loss = get_f32(&r);
	t->reference_dbm = get_f32(&r);
	t->residual_db = get_f32(&r);
	t->map_distance = (int32_t)get_u32(&r);
	t->map_bearing = (int32_t)get_u32(&r);
	t->map_relative = (int32_t)get_u32(&r);
	t->map_east = (int32_t)get_u32(&r);
	t->map_north = (int32_t)get_u32(&r);

	if (record->kind == DIAG_RECORD_TRACKER) {
		get_bytes(&r, t->key, MESHCORE_KEY_BYTES);
		t->sample_count = samples;
		for (size_t i = 0; i < samples; i++) {
			t->samples[i] = get_u32(&r);
		}
	} else {
		for (size_t i = 0; i < record->satellite_count; i++) {
			const uint8_t flags = get_u8(&r);
			struct diag_satellite *sat = &record->satellites[i];

			sat->system = system_from_code(flags & 0x0Fu);
			sat->is_tracked = (flags & 0x10u) != 0;
			sat->is_corrected = (flags & 0x20u) != 0;
			sat->has_signal = (flags & 0x40u) != 0;
			sat->prn = get_u8(&r);
			sat->snr = get_u8(&r);
			const uint8_t angles = get_u8(&r);

			sat->elevation = angles & 0x7Fu;
			sat->azimuth = (uint16_t)(((angles >> 7) & 0x01u) << 8) |
				get_u8(&r);
		}
	}
	while (r.pos < length - CRC_BYTES) {
		if (get_u8(&r) != 0) {
			r.ok = false;
		}
	}
	return r.ok && r.pos == length - CRC_BYTES;
}

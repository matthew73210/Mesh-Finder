#include "satellites.h"

#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "gnss_parse.h"

static const char *const talkers[SATELLITE_TALKERS] = {"GP", "GL", "GA", "GB", "GQ", "GI"};
static struct k_spinlock satellite_lock;
static uint8_t boot_peak_cn0;
static uint32_t last_signal_ms;
static struct {
	struct satellite_signal row;
	uint32_t seen_ms;
} recent[SATELLITE_CAPACITY];

int satellite_talker(const char *nmea_header)
{
	for (int i = 0; i < SATELLITE_TALKERS; ++i) {
		if (nmea_header[1] == talkers[i][0] && nmea_header[2] == talkers[i][1]) {
			return i;
		}
	}
	/* Some receivers use BD for BeiDou and QZ for QZSS. */
	if (nmea_header[1] == 'B' && nmea_header[2] == 'D') {
		return SAT_BDS;
	}
	if (nmea_header[1] == 'Q' && nmea_header[2] == 'Z') {
		return SAT_QZSS;
	}
	return -1;
}

const char *satellite_talker_name(uint8_t talker)
{
	return talkers[talker];
}

const char *satellite_system(enum satellite_constellation system)
{
	static const char *const names[] = {"GPS", "GLO", "GAL", "BDS", "QZSS", "NavIC", "SBAS"};

	return names[system];
}

static enum satellite_constellation system_for_id(uint8_t talker, uint8_t id)
{
	/* Unicore NMEA satellite identifiers, including talker-specific SBAS ranges. */
	static const uint8_t sbas_first[] = {33, 33, 37, 65, 33, 33};
	static const uint8_t sbas_last[] = {64, 64, 64, 79, 64, 64};

	if ((id >= sbas_first[talker] && id <= sbas_last[talker]) ||
	    (talker == SAT_GPS && id >= 120 && id <= 158)) {
		return SAT_SBAS;
	}
	return talker;
}

static int32_t read_unsigned(const char *field, uint8_t base, int32_t max, int32_t missing)
{
	int32_t value;

	if (field[0] == '\0') {
		return missing;
	}
	const char *digits = base == 16 ? "0123456789abcdefABCDEF" : "0123456789";
	const size_t length = strspn(field, digits);

	return length <= 3 && field[length] == '\0' &&
		gnss_parse_atoi(field, base, &value) == 0 && value <= max ?
		value : -1;
}

static bool fresh(size_t i, uint32_t now)
{
	return recent[i].row.id != 0 && now - recent[i].seen_ms <= 15000;
}

static void record_signal(const struct satellite_signal *row, uint32_t now)
{
	size_t oldest = 0;

	for (size_t i = 0; i < ARRAY_SIZE(recent); ++i) {
		const struct satellite_signal *existing = &recent[i].row;

		if (existing->talker == row->talker && existing->id == row->id &&
		    existing->signal == row->signal) {
			oldest = i;
			break;
		}
		if (fresh(oldest, now) &&
		    (!fresh(i, now) || now - recent[i].seen_ms > now - recent[oldest].seen_ms)) {
			oldest = i;
		}
	}
	recent[oldest].row = *row;
	recent[oldest].seen_ms = now;
}

bool satellite_has_signal(const struct satellite_signal *row)
{
	return row->cn0 != 0 && row->cn0 != SATELLITE_CN0_UNKNOWN;
}

bool satellites_record_gsv(const char *const *fields, size_t count)
{
	const int talker = satellite_talker(fields[0]);

	if (talker < 0 || count < 4 || count > 21 ||
	    (count - 4) % 4 > 1) {
		return false;
	}
	const int signal = (count - 4) % 4 == 1 ?
		read_unsigned(fields[count - 1], 16, 0xF, SATELLITE_SIGNAL_UNKNOWN) :
		SATELLITE_SIGNAL_UNKNOWN;

	if (signal < 0) {
		return false;
	}
	struct satellite_signal rows[4];
	size_t row_count = 0;

	for (size_t i = 4; i + 3 < count; i += 4) {
		const int id = read_unsigned(fields[i], 10, UINT8_MAX, 0);
		const int elevation = read_unsigned(fields[i + 1], 10, 90, SATELLITE_ELEVATION_UNKNOWN);
		const int azimuth = read_unsigned(fields[i + 2], 10, 359, SATELLITE_AZIMUTH_UNKNOWN);
		const int cn0 = read_unsigned(fields[i + 3], 10, 99, SATELLITE_CN0_UNKNOWN);

		if (id <= 0 || elevation < 0 || azimuth < 0 || cn0 < 0) {
			continue;
		}
		rows[row_count++] = (struct satellite_signal){
			.talker = talker, .system = system_for_id(talker, id), .id = id,
			.signal = signal, .elevation = elevation, .azimuth = azimuth, .cn0 = cn0,
		};
	}
	const uint32_t now = k_uptime_get_32();
	k_spinlock_key_t key = k_spin_lock(&satellite_lock);

	for (size_t i = 0; i < row_count; ++i) {
		record_signal(&rows[i], now);
		if (satellite_has_signal(&rows[i])) {
			boot_peak_cn0 = MAX(boot_peak_cn0, rows[i].cn0);
			last_signal_ms = now;
		}
	}
	k_spin_unlock(&satellite_lock, key);
	return true;
}

size_t satellites_snapshot(struct satellite_signal rows[SATELLITE_CAPACITY],
			   struct satellite_summary *summary)
{
	const uint32_t now = k_uptime_get_32();
	uint8_t seen[SATELLITE_TALKERS][32] = {0};
	struct satellite_summary current = {0};
	size_t signals = 0;
	k_spinlock_key_t key = k_spin_lock(&satellite_lock);

	for (size_t i = 0; i < ARRAY_SIZE(recent); ++i) {
		if (!fresh(i, now)) {
			continue;
		}
		const struct satellite_signal *row = &recent[i].row;

		if (rows != NULL) {
			rows[signals] = *row;
		}
		signals++;
		if (summary != NULL) {
			uint8_t *bucket = &seen[row->talker][row->id / 8];
			const uint8_t bit = BIT(row->id % 8);

			current.visible += (*bucket & bit) == 0;
			*bucket |= bit;
			if (satellite_has_signal(row)) {
				current.measured_signals++;
				current.peak_cn0 = MAX(current.peak_cn0, row->cn0);
			}
		}
	}
	current.boot_peak_cn0 = boot_peak_cn0;
	current.last_signal_ms = last_signal_ms;
	k_spin_unlock(&satellite_lock, key);
	if (summary != NULL) {
		*summary = current;
	}
	return signals;
}

static int strongest_first(const void *left, const void *right)
{
	const struct satellite_signal *a = left;
	const struct satellite_signal *b = right;

	if (a->cn0 != b->cn0) {
		return (int)b->cn0 - a->cn0;
	}
	if (a->system != b->system) {
		return (int)a->system - b->system;
	}
	return (int)a->id - b->id;
}

size_t satellites_received(struct satellite_signal rows[SATELLITE_CAPACITY],
			   struct satellite_summary *summary)
{
	const size_t total = satellites_snapshot(rows, summary);
	size_t measured = 0;

	for (size_t i = 0; i < total; ++i) {
		if (satellite_has_signal(&rows[i])) {
			rows[measured++] = rows[i];
		}
	}
	qsort(rows, measured, sizeof(rows[0]), strongest_first);

	uint8_t seen[SAT_SBAS + 1][32] = {0};
	size_t received = 0;

	for (size_t i = 0; i < measured; ++i) {
		const uint8_t bit = BIT(rows[i].id % 8);
		uint8_t *bucket = &seen[rows[i].system][rows[i].id / 8];

		if ((*bucket & bit) == 0) {
			*bucket |= bit;
			rows[received++] = rows[i];
		}
	}
	return received;
}

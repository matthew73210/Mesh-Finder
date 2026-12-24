#include "satellites.h"

#include <stdlib.h>
#include <zephyr/kernel.h>

static struct k_spinlock satellite_lock;
static struct {
	struct gnss_satellite row;
	uint32_t seen_ms;
	bool present;
} recent[SATELLITE_CAPACITY];
static uint8_t boot_peak_cn0;
static uint32_t last_signal_ms;

const char *satellite_system(enum gnss_system system)
{
	switch (system) {
	case GNSS_SYSTEM_GPS:
		return "GPS";
	case GNSS_SYSTEM_GPS_L5:
		return "GPS5";
	case GNSS_SYSTEM_GLONASS:
		return "GLO";
	case GNSS_SYSTEM_GALILEO:
		return "GAL";
	case GNSS_SYSTEM_GALILEO_L5:
		return "GAL5";
	case GNSS_SYSTEM_BEIDOU:
		return "BDS";
	case GNSS_SYSTEM_BEIDOU_B1C:
		return "BDS1C";
	case GNSS_SYSTEM_BEIDOU_B2A:
		return "BDS2A";
	case GNSS_SYSTEM_QZSS:
		return "QZSS";
	case GNSS_SYSTEM_QZSS_L5:
		return "QZSS5";
	case GNSS_SYSTEM_QZSS_L1S:
		return "QZL1S";
	case GNSS_SYSTEM_IRNSS:
		return "NavIC";
	case GNSS_SYSTEM_SBAS:
		return "SBAS";
	case GNSS_SYSTEM_IMES:
		return "IMES";
	default:
		return "?";
	}
}

bool satellite_has_signal(const struct gnss_satellite *row)
{
	return row->is_tracked && row->snr != 0;
}

static bool fresh(size_t i, uint32_t now)
{
	return recent[i].present && now - recent[i].seen_ms <= 15000;
}

static void record_signal(const struct gnss_satellite *row, uint32_t now)
{
	size_t oldest = 0;

	for (size_t i = 0; i < ARRAY_SIZE(recent); ++i) {
		const struct gnss_satellite *existing = &recent[i].row;

		if (recent[i].present && existing->system == row->system && existing->prn == row->prn) {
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
	recent[oldest].present = true;
}

static void receive_satellites(const struct device *dev, const struct gnss_satellite *rows,
			       uint16_t count)
{
	ARG_UNUSED(dev);
	const uint32_t now = k_uptime_get_32();
	k_spinlock_key_t key = k_spin_lock(&satellite_lock);

	for (size_t i = 0; i < count; ++i) {
		record_signal(&rows[i], now);
		if (satellite_has_signal(&rows[i])) {
			boot_peak_cn0 = MAX(boot_peak_cn0, rows[i].snr);
			last_signal_ms = now;
		}
	}
	k_spin_unlock(&satellite_lock, key);
}

GNSS_DT_SATELLITES_CALLBACK_DEFINE(DT_ALIAS(survey_gnss), receive_satellites);

size_t satellites_snapshot(struct gnss_satellite rows[SATELLITE_CAPACITY],
			   struct satellite_summary *summary)
{
	const uint32_t now = k_uptime_get_32();
	struct satellite_summary current = {0};
	k_spinlock_key_t key = k_spin_lock(&satellite_lock);

	for (size_t i = 0; i < ARRAY_SIZE(recent); ++i) {
		if (!fresh(i, now)) {
			continue;
		}
		const struct gnss_satellite *row = &recent[i].row;

		if (rows != NULL) {
			rows[current.visible] = *row;
		}
		current.visible++;
		if (satellite_has_signal(row)) {
			current.measured_signals++;
			current.peak_cn0 = MAX(current.peak_cn0, row->snr);
		}
	}
	current.boot_peak_cn0 = boot_peak_cn0;
	current.last_signal_ms = last_signal_ms;
	k_spin_unlock(&satellite_lock, key);
	if (summary != NULL) {
		*summary = current;
	}
	return current.visible;
}

static int strongest_first(const void *left, const void *right)
{
	const struct gnss_satellite *a = left;
	const struct gnss_satellite *b = right;

	if (a->snr != b->snr) {
		return (int)b->snr - a->snr;
	}
	if (a->system != b->system) {
		return (int)a->system - b->system;
	}
	return (int)a->prn - b->prn;
}

size_t satellites_received(struct gnss_satellite rows[SATELLITE_CAPACITY],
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
	return measured;
}

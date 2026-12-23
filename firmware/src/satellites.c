#include "satellites.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

static struct k_spinlock satellite_lock;
static struct {
	struct gnss_satellite sat;
	int64_t seen_ms;
} recent[SATELLITE_CAPACITY];
static size_t count;

static bool fresh(int64_t now, int64_t seen)
{
	return now - seen <= 15000;
}

static void receive_satellites(const struct device *dev, const struct gnss_satellite *list,
			       uint16_t size)
{
	ARG_UNUSED(dev);
	const int64_t now = k_uptime_get();
	gnss_systems_t systems = 0;

	for (size_t i = 0; i < size; ++i) {
		systems |= list[i].system;
	}
	k_spinlock_key_t lock = k_spin_lock(&satellite_lock);
	size_t retained = 0;

	/* The generic driver publishes a GSV group at a time. Keep other groups. */
	for (size_t i = 0; i < count; ++i) {
		if (!(recent[i].sat.system & systems) && fresh(now, recent[i].seen_ms)) {
			recent[retained++] = recent[i];
		}
	}
	const size_t added = MIN(size, ARRAY_SIZE(recent) - retained);

	for (size_t i = 0; i < added; ++i) {
		recent[retained + i].sat = list[i];
		recent[retained + i].seen_ms = now;
	}
	count = retained + added;
	k_spin_unlock(&satellite_lock, lock);
}

GNSS_DT_SATELLITES_CALLBACK_DEFINE(DT_ALIAS(survey_gnss), receive_satellites);

size_t satellites_snapshot(struct gnss_satellite rows[SATELLITE_CAPACITY])
{
	const int64_t now = k_uptime_get();
	k_spinlock_key_t lock = k_spin_lock(&satellite_lock);
	size_t copied = 0;

	for (size_t i = 0; i < count; ++i) {
		if (fresh(now, recent[i].seen_ms)) {
			rows[copied++] = recent[i].sat;
		}
	}
	k_spin_unlock(&satellite_lock, lock);
	return copied;
}

const char *satellite_system(enum gnss_system system)
{
	switch (system) {
	case GNSS_SYSTEM_GPS: return "GPS";
	case GNSS_SYSTEM_GLONASS: return "GLO";
	case GNSS_SYSTEM_GALILEO: return "GAL";
	case GNSS_SYSTEM_BEIDOU: return "BDS";
	case GNSS_SYSTEM_QZSS: return "QZSS";
	case GNSS_SYSTEM_IRNSS: return "IRN";
	case GNSS_SYSTEM_SBAS: return "SBAS";
	case GNSS_SYSTEM_IMES: return "IMES";
	case GNSS_SYSTEM_GPS_L5: return "GPS L5";
	case GNSS_SYSTEM_GALILEO_L5: return "GAL L5";
	case GNSS_SYSTEM_QZSS_L5: return "QZSS L5";
	case GNSS_SYSTEM_BEIDOU_B1C: return "BDS B1C";
	case GNSS_SYSTEM_BEIDOU_B2A: return "BDS B2A";
	case GNSS_SYSTEM_QZSS_L1S: return "QZSS L1S";
	default: return "?";
	}
}

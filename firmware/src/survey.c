#include "survey.h"

#define FIX_MAX_AGE_MS 2500

enum fix_state survey_fix_state(const struct survey_state *state, int64_t at_ms)
{
	if (state->gnss_updates == 0) {
		return FIX_WAITING;
	}
	if (!state->latest_fix.valid) {
		return FIX_UNAVAILABLE;
	}
	if (at_ms < state->latest_fix.acquired_ms ||
	    at_ms - state->latest_fix.acquired_ms > FIX_MAX_AGE_MS) {
		return FIX_STALE;
	}
	return FIX_FRESH;
}

void survey_update_fix(struct survey_state *state, const struct survey_fix *fix)
{
	state->gnss_updates++;
	state->latest_fix = *fix;
	state->latest_fix.valid = fix->valid && fix->satellites != 0 &&
		fix->latitude_ndeg >= -90000000000LL && fix->latitude_ndeg <= 90000000000LL &&
		fix->longitude_ndeg >= -180000000000LL && fix->longitude_ndeg <= 180000000000LL;
	if (state->latest_fix.valid && state->first_fix_ms == 0) {
		state->first_fix_ms = fix->acquired_ms;
	}
}

struct observation survey_observe(struct survey_state *state, int64_t received_ms,
				  uint16_t bytes, int16_t rssi_dbm, int8_t snr_db)
{
	struct observation packet = {
		.number = state->latest_packet.number + 1,
		.received_ms = received_ms,
		.bytes = bytes,
		.rssi_dbm = rssi_dbm,
		.snr_db = snr_db,
	};

	if (survey_fix_state(state, received_ms) == FIX_FRESH) {
		packet.tagged = true;
		packet.fix = state->latest_fix;
		state->tagged_packets++;
	}

	state->latest_packet = packet;
	return packet;
}

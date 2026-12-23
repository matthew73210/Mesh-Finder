#include "discovery.h"

#include <string.h>
#include <monocypher-ed25519.h>

enum {
	ADVERT_HEADER = 0x10,
	ROUTE_MASK = 0x03,
	TIMESTAMP_BYTES = 4,
	SIGNATURE_BYTES = 64,
	SIGNED_PREFIX_BYTES = MESHCORE_KEY_BYTES + TIMESTAMP_BYTES,
	ADVERT_FIXED_BYTES = SIGNED_PREFIX_BYTES + SIGNATURE_BYTES,
	APP_DATA_MAX_BYTES = 32,
	MAX_PATH_BYTES = 64,
};

bool meshcore_advert_candidate(const uint8_t *frame, size_t length)
{
	return length >= 2 + ADVERT_FIXED_BYTES && length <= MESHCORE_ADVERT_MAX_BYTES &&
	       (frame[0] & ~ROUTE_MASK) == ADVERT_HEADER;
}

static bool decode_app_data(const uint8_t *app, size_t length, struct meshcore_advert *advert)
{
	if (length == 0) {
		return true;
	}

	const uint8_t flags = app[0];
	size_t name_offset = 1;

	if (flags & 0x10) {
		name_offset += 8; /* Advertised coordinates are outside survey observations. */
	}
	if (flags & 0x20) {
		name_offset += 2;
	}
	if (flags & 0x40) {
		name_offset += 2;
	}
	if (name_offset > length || (!(flags & 0x80) && name_offset != length)) {
		return false;
	}

	advert->role = flags & 0x0f;
	for (size_t i = 0; i < length - name_offset; ++i) {
		const uint8_t ch = app[name_offset + i];

		/* Restrict names to safe single-column characters for the display and console. */
		advert->name[i] = ch >= ' ' && ch <= '~' && ch != '"' && ch != '\\' ? ch : '?';
	}
	return true;
}

bool meshcore_decode_advert(const uint8_t *frame, size_t length, struct meshcore_advert *advert)
{
	if (!meshcore_advert_candidate(frame, length)) {
		return false;
	}

	const uint8_t route = frame[0] & ROUTE_MASK;
	const size_t path_index = route == 0 || route == 3 ? 5 : 1;
	const uint8_t packed_path = frame[path_index];
	const uint8_t hops = packed_path & 0x3f;
	const uint8_t hash_bytes = (packed_path >> 6) + 1;
	const size_t path_bytes = hops * hash_bytes;
	const size_t offset = path_index + 1 + path_bytes;

	if (hash_bytes == 4 || path_bytes > MAX_PATH_BYTES ||
	    offset + ADVERT_FIXED_BYTES > length) {
		return false;
	}

	const size_t app_length = length - offset - ADVERT_FIXED_BYTES;
	const uint8_t *payload = frame + offset;
	const uint8_t *app = payload + ADVERT_FIXED_BYTES;
	struct meshcore_advert parsed = {0};

	if (app_length > APP_DATA_MAX_BYTES || !decode_app_data(app, app_length, &parsed)) {
		return false;
	}

	uint8_t message[SIGNED_PREFIX_BYTES + APP_DATA_MAX_BYTES];

	memcpy(message, payload, SIGNED_PREFIX_BYTES);
	memcpy(message + SIGNED_PREFIX_BYTES, app, app_length);
	if (crypto_ed25519_check(payload + SIGNED_PREFIX_BYTES, payload, message,
				 SIGNED_PREFIX_BYTES + app_length) != 0) {
		return false;
	}

	memcpy(parsed.key, payload, sizeof(parsed.key));
	parsed.signed_advert = true;
	const uint8_t *ts = payload + MESHCORE_KEY_BYTES;

	parsed.timestamp = (uint32_t)ts[0] | (uint32_t)ts[1] << 8 |
			   (uint32_t)ts[2] << 16 | (uint32_t)ts[3] << 24;
	parsed.hops = hops;
	if (hops == 0) {
		parsed.path = ADVERT_ZERO_HOP;
	} else {
		parsed.path = route <= 1 ? ADVERT_FLOOD_RELAY : ADVERT_DIRECT_PATH;
	}
	*advert = parsed;
	return true;
}

bool discovery_record(struct discovery *nodes, const struct meshcore_advert *advert)
{
	size_t position = 0;

	while (position < nodes->count &&
	       memcmp(nodes->recent[position].key, advert->key, MESHCORE_KEY_BYTES) != 0) {
		++position;
	}
	const bool added = position == nodes->count;
	struct meshcore_advert entry = *advert;

	if (added) {
		if (nodes->count < DISCOVERY_CAPACITY) {
			nodes->count++;
		} else {
			position--;
		}
	} else if (!advert->signed_advert && nodes->recent[position].signed_advert) {
		entry = nodes->recent[position];
	} else if (advert->signed_advert == nodes->recent[position].signed_advert &&
		   advert->timestamp < nodes->recent[position].timestamp) {
		/* An older repeat can update route evidence, while keeping newer metadata. */
		entry = nodes->recent[position];
		entry.path = advert->path;
		entry.hops = advert->hops;
	}

	memmove(nodes->recent + 1, nodes->recent, position * sizeof(*nodes->recent));
	nodes->recent[0] = entry;
	return added;
}

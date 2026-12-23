#ifndef MESH_FINDER_DISCOVERY_H
#define MESH_FINDER_DISCOVERY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
	MESHCORE_KEY_BYTES = 32,
	MESHCORE_ADVERT_MAX_BYTES = 2 + 4 + 64 + 100 + 32,
	DISCOVERY_CAPACITY = 24,
};

enum advert_path {
	ADVERT_ZERO_HOP,
	ADVERT_FLOOD_RELAY,
	ADVERT_DIRECT_PATH,
};

struct meshcore_advert {
	uint8_t key[MESHCORE_KEY_BYTES];
	uint32_t timestamp;
	enum advert_path path;
	uint8_t hops;
	uint8_t role;
	bool signed_advert;
	char name[32];
};

struct discovery {
	struct meshcore_advert recent[DISCOVERY_CAPACITY];
	size_t count;
};

bool meshcore_advert_candidate(const uint8_t *frame, size_t length);
bool meshcore_decode_advert(const uint8_t *frame, size_t length, struct meshcore_advert *advert);
bool discovery_record(struct discovery *nodes, const struct meshcore_advert *advert);

#endif

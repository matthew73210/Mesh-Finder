#ifndef MESH_FINDER_ACTIVE_H
#define MESH_FINDER_ACTIVE_H

#include "discovery.h"

enum {
	ACTIVE_DISCOVER_BYTES = 12,
	ACTIVE_PING_BYTES = 53,
	ACTIVE_ROLE_REPEATER = 2,
	ACTIVE_ROLE_SENSOR = 4,
};

struct active_probe {
	uint32_t tag;
	uint8_t requester_hash;
	uint8_t target[MESHCORE_KEY_BYTES];
	uint8_t secret[32];
};

struct active_reply {
	uint32_t clock;
	uint8_t status;
};

void active_discover_request(uint8_t frame[ACTIVE_DISCOVER_BYTES], uint32_t tag);
bool active_reply_candidate(const uint8_t *frame, size_t length);
bool active_decode_discovery(const uint8_t *frame, size_t length, uint32_t tag,
			     struct meshcore_advert *node, int *remote_snr_qdb);
int active_ping_request(struct active_probe *probe, uint8_t frame[ACTIVE_PING_BYTES],
			const uint8_t target[MESHCORE_KEY_BYTES], uint32_t tag);
bool active_decode_ping(const struct active_probe *probe, const uint8_t *frame,
			size_t length, struct active_reply *reply);
void active_clear_probe(struct active_probe *probe);

#endif

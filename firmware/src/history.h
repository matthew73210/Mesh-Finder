#ifndef MESH_FINDER_HISTORY_H
#define MESH_FINDER_HISTORY_H

#include "discovery.h"
#include "survey.h"

enum evidence_kind {
	EVIDENCE_RF,
	EVIDENCE_SIGNED_ADVERT,
	EVIDENCE_DISCOVERY,
	EVIDENCE_PING,
};

struct evidence {
	enum evidence_kind kind;
	uint8_t key[MESHCORE_KEY_BYTES];
	uint8_t path;
	uint8_t hops;
	int8_t remote_snr_qdb;
};

struct history_record {
	struct observation packet;
	struct evidence evidence;
	uint64_t id;
	uint64_t boot;
};

enum { HISTORY_PAGE_SIZE = 8 };

int history_open(void);
int history_clear(void);
int history_append(const struct observation *packet, const struct evidence *evidence);
int history_read(uint64_t after, struct history_record records[HISTORY_PAGE_SIZE], size_t *count);
size_t history_count(void);
uint64_t history_last_id(void);

#endif

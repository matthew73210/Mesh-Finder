#ifndef MESH_FINDER_UC6580_H
#define MESH_FINDER_UC6580_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { UC6580_TRACE_LINES = 16, UC6580_TRACE_WIDTH = 112 };

struct uc6580_report {
	const char *configuration;
	uint32_t initial_mask, requested_mask, active_mask;
	bool initial_known, active_known;
	uint32_t gga, gga_fix, rmc, rmc_fix, gsa, gsv, txt;
	uint32_t checksum_errors, parse_errors, paired, gga_only, conflicting, fail_replies;
	uint32_t ephemeris_ms;
	uint32_t nav_period_ms, observed_period_ms, requested_period_ms;
	uint32_t command_tx_errors;
	int gga_quality;
	int ephemeris_level;
	char rmc_status;
	char product[33], capabilities[33], firmware[33];
};

struct uc6580_trace_line {
	uint32_t received_ms;
	char text[UC6580_TRACE_WIDTH];
};

void uc6580_start(void);
void uc6580_service(int64_t now);
int uc6580_recheck(void);
int64_t uc6580_fix_ingress_ms(void);
void uc6580_read_report(struct uc6580_report *report);
void uc6580_read_trace(struct uc6580_trace_line trace[UC6580_TRACE_LINES]);

#endif

// What a panel says of itself (EDID): the parts without hardware.
#pragma once
#include <stdint.h>
#include <string.h>

enum : uint32_t { EDID_BLOCK = 128 };

static inline bool
edid_block_ok(const uint8_t *b)
{
	uint8_t sum = 0;
	for (uint32_t i = 0; i < EDID_BLOCK; i++) {
		sum = (uint8_t)(sum + b[i]);
	}
	return sum == 0;
}

static inline bool
edid_ok(const uint8_t *b)
{
	static const uint8_t head[8] = {0, 255, 255, 255, 255, 255, 255, 0};
	return memcmp(b, head, 8) == 0 && b[18] == 1 && edid_block_ok(b);
}

// Takes the serial numbers and names out: what is left says the colours, the size and the timings.
static inline void
edid_nameless(uint8_t *e)
{
	memset(e + 12, 0, 4);                                                   // serial number
	memset(e + 16, 0, 2);                                                   // week and year
	for (uint32_t at = 54; at < 126; at += 18) {
		if (!e[at] && !e[at + 1] && e[at + 3] != 0xfd) {
			memset(e + at, 0, 18);
		}
	}
}

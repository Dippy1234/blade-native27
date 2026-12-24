// SPDX-License-Identifier: MIT
// The numbers for lighting an outside monitor over DisplayPort: from its description (EDID) and what it said over the side channel to the
// words the chip wants. Worked out as in Linux's i915 v6.12 (intel_display.c, intel_ddi.c, intel_dp_link_training.c; MIT).
// No hardware here: tests/test_thunder_light.py runs it.
#pragma once
#include <stdint.h>

struct LightTiming {
	uint32_t khz, across, across_all, sync_at, sync_end, down, down_all, down_sync_at, down_sync_end;
	bool sync_up, down_sync_up;             // the sync pulses' direction
};

// The size the monitor likes best: the first timing of its description. False: not one we can show.
static inline bool
lightTiming(const uint8_t edid[128], LightTiming *t)
{
	const uint8_t *d = edid + 54;
	const uint32_t gap = d[3] | (d[4] & 15u) << 8, down_gap = d[6] | (d[7] & 15u) << 8;

	t->khz = (uint32_t)(d[0] | d[1] << 8) * 10;
	t->across = d[2] | (d[4] & 0xf0u) << 4;
	t->down = d[5] | (d[7] & 0xf0u) << 4;
	t->across_all = t->across + gap;
	t->down_all = t->down + down_gap;
	t->sync_at = t->across + (d[8] | (d[11] & 0xc0u) << 2);
	t->sync_end = t->sync_at + (d[9] | (d[11] & 0x30u) << 4);
	t->down_sync_at = t->down + (d[10] >> 4 | (d[11] & 0x0cu) << 2);
	t->down_sync_end = t->down_sync_at + ((d[10] & 15u) | (d[11] & 3u) << 4);
	const bool own_sync = (d[17] & 0x18) == 0x18;
	t->sync_up = own_sync && (d[17] & 2);
	t->down_sync_up = own_sync && (d[17] & 4);
	return t->khz >= 25000 && !(d[17] & 0x80) && t->across >= 640 && t->across <= 5120 && t->across % 8 == 0 && t->down >= 480 && t->down <= 4096 &&
	    gap >= 32 && down_gap >= 8 && t->across_all <= 8192 && t->down_all <= 8192 && t->sync_at > t->across && t->sync_end > t->sync_at &&
	    t->sync_end <= t->across_all && t->down_sync_at > t->down && t->down_sync_end > t->down_sync_at && t->down_sync_end <= t->down_all;
}

// The same picture 60 times a second with short pauses (VESA CVT, reduced blanking): for a line too slow for the monitor's own speed.
static inline bool
lightSlower(LightTiming *t)
{
	const uint32_t across = t->across, down = t->down;
	const uint32_t sync = across * 3 == down * 4 ? 4 : across * 9 == down * 16 ? 5 : across * 10 == down * 16 ? 6 : 10;
	const uint32_t least = 3 + sync + 6, pause = 460 * 60 * down / (1000000 - 460 * 60) + 1, down_all = down + (pause > least ? pause : least);
	const uint32_t khz = (across + 160) * down_all * 3 / 50 / 250 * 250;

	if (khz >= t->khz) {
		return false;
	}
	*t = {};
	t->khz = khz;
	t->across = across;
	t->down = down;
	t->across_all = across + 160;
	t->down_all = down_all;
	t->sync_at = across + 48;
	t->sync_end = across + 80;
	t->down_sync_at = down + 3;
	t->down_sync_end = down + 3 + sync;
	t->sync_up = true;
	return true;
}

// The description as macOS may see it: no serial number (programs can read it), no further blocks.
static inline void
lightNameless(uint8_t edid[128])
{
	uint32_t sum = 0;
	for (uint32_t i = 12; i < 16; i++) {
		edid[i] = 0;
	}
	for (uint32_t at = 54; at < 126; at += 18) {
		if (!edid[at] && !edid[at + 1] && !edid[at + 2] && edid[at + 3] == 0xff) {
			edid[at + 3] = 0x10;            // "nothing here"
			for (uint32_t i = 4; i < 18; i++) {
				edid[at + i] = 0;
			}
		}
	}
	edid[126] = 0;
	for (uint32_t i = 0; i < 127; i++) {
		sum += edid[i];
	}
	edid[127] = (uint8_t)(0u - sum);
}

struct LightLink {
	uint32_t code, khz, lanes;              // DisplayPort's own number for the speed, kHz of a lane (540000: 5.4 Gbit/s), lanes
	bool framing, third;                    // enhanced framing; the third training pattern
	uint32_t data_m, data_n, link_m, link_n;
};

static inline void
lightRatio(uint32_t m, uint32_t n, uint32_t fixed, uint32_t *to_m, uint32_t *to_n)
{
	*to_n = fixed;
	*to_m = (uint32_t)((uint64_t)m * fixed / n);
	while (*to_m > 0xffffff || *to_n > 0xffffff) {
		*to_m >>= 1;
		*to_n >>= 1;
	}
}

// caps: the monitor's first 16 bytes. Never faster than 5.4 Gbit/s a lane: more needs a higher voltage for the chip. False: too narrow.
static inline bool
lightLink(const uint8_t caps[16], uint32_t dots_khz, LightLink *l)
{
	const uint8_t speed = caps[1] > 0x14 ? 0x14 : caps[1];
	l->lanes = caps[2] & 0x1f;
	if ((speed != 6 && speed != 0x0a && speed != 0x14) || (l->lanes != 1 && l->lanes != 2 && l->lanes != 4) || !dots_khz) {
		return false;
	}
	l->code = speed;
	l->khz = speed * 27000u;
	l->framing = caps[0] >= 0x11 && (caps[2] & 0x80);
	l->third = caps[0] >= 0x12 && (caps[2] & 0x40);
	const uint32_t need = dots_khz * 3, have = l->khz * l->lanes;          // kB a second, 24 bits a dot
	if (need > have) {
		return false;
	}
	lightRatio(need, have, 0x8000000, &l->data_m, &l->data_n);
	lightRatio(dots_khz, l->khz, 0x80000, &l->link_m, &l->link_n);
	return true;
}

// status: the bytes 0x202 to 0x207.
static inline bool
lightClockRight(const uint8_t status[6], uint32_t lanes)
{
	for (uint32_t i = 0; i < lanes; i++) {
		if (!(status[i / 2] >> (i % 2 * 4) & 1)) {
			return false;
		}
	}
	return true;
}

static inline bool
lightAllRight(const uint8_t status[6], uint32_t lanes)
{
	for (uint32_t i = 0; i < lanes; i++) {
		if ((status[i / 2] >> (i % 2 * 4) & 7) != 7) {
			return false;
		}
	}
	return status[2] & 1;
}

// What the monitor asks each lane to be: strength 0 to 3, lift 0 to 3, together at most 3.
static inline void
lightAdjust(const uint8_t status[6], uint32_t lanes, uint8_t set[4])
{
	uint32_t strong = 0, lift = 0;
	for (uint32_t i = 0; i < lanes; i++) {
		const uint32_t ask = status[4 + i / 2] >> (i % 2 * 4) & 15;
		strong = (ask & 3) > strong ? ask & 3 : strong;
		lift = ask >> 2 > lift ? ask >> 2 : lift;
	}
	strong = strong > 3 - lift ? 3 - lift : strong;         // the lift comes first, as in Linux
	for (uint32_t i = 0; i < 4; i++) {
		set[i] = i < lanes ? (uint8_t)(strong | (strong == 3 ? 4 : 0) | lift << 3 | (lift == 3 ? 0x20 : 0)) : 0;
	}
}

// The test picture: eight colour bars, a white frame two dots wide at the very edge.
static inline uint32_t
lightDot(uint32_t x, uint32_t y, uint32_t across, uint32_t down)
{
	static const uint32_t bars[8] = {0xffffff, 0xffff00, 0x00ffff, 0x00ff00, 0xff00ff, 0xff0000, 0x0000ff, 0x202020};
	if (x < 2 || y < 2 || x + 2 >= across || y + 2 >= down) {
		return 0xffffff;
	}
	return bars[x * 8 / across];
}

// The screen's supply of picture data (Tiger Lake, one linear 32-bit plane): the refill mark for level 0, or 0: leave it alone.
// The chip refills its buffer when it falls below this many blocks of 512 bytes, or lines. Names as in Linux' skl_watermark_regs.h
// and skl_universal_plane_regs.h: PLANE_WM_EN 31, LINES 26:14, BLOCKS 11:0; PLANE_BUF_CFG end 26:16, start 10:0.
#pragma once
#include <stdint.h>

static inline uint32_t supply_mark(uint32_t now, uint32_t buffer, uint32_t row_bytes)
{
	const uint32_t start = buffer & 0x7ff, end = buffer >> 16 & 0x7ff, row = (row_bytes + 511) / 512;
	uint32_t lines = now >> 14 & 0x1fff, blocks = now & 0xfff;

	if (!(now >> 31) || (now >> 30 & 1) || end <= start || !row || row > 64) {
		return 0;                       // off, or in a form we do not know
	}
	const uint32_t have = end - start + 1;
	if (lines < 12) {
		lines = 12;
	}
	if (blocks < lines * row) {
		blocks = lines * row;
	}
	return blocks <= have / 2 ? 1u << 31 | lines << 14 | blocks : 0;        // never close to all of the buffer
}

// The marks of the deeper levels, as Linux 6.11 works them out for this chip (skl_watermark.c: skl_wm_method1 and 2, skl_compute_plane_wm,
// skl_wm_check_vblank), for a linear plane of 4 bytes a dot. A level is used by the chip only when every plane that is on allows it.
enum { SUPPLY_LEVELS = 6, SUPPLY_MOST_LINES = 31 };
struct supply_screen {
	uint32_t kilohertz, dots_a_line;        // of the pipe: dots a millisecond, and with the pause between two lines
	uint32_t pause_lines;                   // lines without a picture
};

// 0: this level does not fit. room: the plane's part of the buffer, in blocks.
static inline uint32_t supply_level(const struct supply_screen *s, uint32_t width, uint32_t room, uint32_t microseconds)
{
	if (!microseconds || microseconds > 257 || !s->dots_a_line || !s->kilohertz || !width) {
		return 0;
	}
	const uint32_t line = (width * 4 + 511) / 512 + 1;      // blocks a line
	const uint32_t dots = microseconds * s->kilohertz, line_time = (s->dots_a_line * 1000 + s->kilohertz - 1) / s->kilohertz;
	const uint32_t in_lines = (uint32_t)(((uint64_t)dots + s->dots_a_line * 1000ULL - 1) / (s->dots_a_line * 1000ULL));
	uint32_t blocks, lines;

	if (microseconds >= line_time) {
		blocks = in_lines * line + 1;
		lines = in_lines;
	} else {
		const uint32_t need = (uint32_t)(((uint64_t)dots * 4 + 511999) / 512000) + 1;
		blocks = need + 1;
		lines = (need + line - 1) / line;
	}
	blocks = blocks < line ? line : blocks;
	if (lines > SUPPLY_MOST_LINES || lines + 4 > s->pause_lines || blocks + (blocks + 9) / 10 + 1 > room) {
		return 0;
	}
	return 1u << 31 | lines << 14 | blocks;
}

// The chip's own times for waking the memory, two answers of four bytes; its first level at 0 means that 3 are missing everywhere.
static inline void supply_times(uint32_t low, uint32_t high, uint32_t to[SUPPLY_LEVELS])
{
	bool open = true;
	for (uint32_t i = 0; i < SUPPLY_LEVELS; i++) {
		to[i] = (i < 4 ? low >> (8 * i) : high >> (8 * (i - 4))) & 0xff;
		open = open && (i == 0 || to[i]);
		to[i] = open ? to[i] : 0;
	}
	if (!to[0]) {
		for (uint32_t i = 0; i < SUPPLY_LEVELS; i++) {
			to[i] += i == 0 || to[i] ? 3 : 0;
		}
	}
	to[0] += 1;                             // the kind of memory chip is not known: Linux adds one then
}

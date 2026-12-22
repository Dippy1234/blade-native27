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

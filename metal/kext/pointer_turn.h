// SPDX-License-Identifier: APSL-2.0
// The pointer on a turned screen. CoreDisplay turns the desktop, but the chip lays the pointer over it, so our driver turns that. Seen on the
// laptop (2026-12-27): IOFBTransform 0x30 puts the desktop's lower edge at the panel's right, 0x50 at its left, 0x60 at its top.
#pragma once
#include <stdint.h>

struct TurnedPlace { int32_t x, y; };

// The top left corner of a picture of width x height at x, y of the turned desktop, on a panel of across x down.
static inline TurnedPlace
pointerTurnedPlace(uint32_t turn, int32_t x, int32_t y, int32_t width, int32_t height, int32_t across, int32_t down)
{
	switch (turn) {
	case 0x30: return { y, down - x - width };
	case 0x50: return { across - y - height, x };
	case 0x60: return { across - x - width, down - y - height };
	default: return { x, y };
	}
}

// The picture itself; its sides are changed over for 0x30 and 0x50.
static inline void
pointerTurnedPicture(uint32_t turn, const uint32_t *from, uint32_t width, uint32_t height, uint32_t *to)
{
	const uint32_t w = turn & 0x10 ? height : width;
	for (uint32_t y = 0; y < height; y++) {
		for (uint32_t x = 0; x < width; x++) {
			const TurnedPlace p = pointerTurnedPlace(turn, (int32_t)x, (int32_t)y, 1, 1, turn & 0x10 ? (int32_t)height : (int32_t)width,
			    turn & 0x10 ? (int32_t)width : (int32_t)height);
			to[(uint32_t)p.y * w + (uint32_t)p.x] = from[y * width + x];
		}
	}
}

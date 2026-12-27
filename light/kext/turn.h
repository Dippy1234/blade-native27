// SPDX-License-Identifier: GPL-2.0-only
// Which way up the picture belongs, from the accelerometer. No kernel calls: tests/turn_view.cpp runs it as an ordinary program.
#pragma once
#include <stdint.h>

// IOGraphics' numbers for a turned picture. What macOS 27 does with them was seen on the laptop (2026-12-27): 0x30 puts the picture's lower edge at
// the panel's right, 0x50 at its left. Apple's old IOFramebuffer::transformLocation has these two the other way round.
enum : uint8_t { kUpright = 0, kTurn90 = 0x30, kTurn180 = 0x60, kTurn270 = 0x50, kNoTurn = 0xff };
// How the sensor sits behind the screen: x and y changed over, then x, then y the other way round.
enum : uint32_t { kMapSwap = 1, kMapX = 2, kMapY = 4 };
// Linux's surface_aggregator_tabletsw: what the controller calls the laptop's shape.
enum : uint32_t { kShut = 0, kLaptop = 1, kStage = 2, kTablet = 3, kUnknownShape = 0xffffffff };

// x to the right, y up, z out of the screen; upright on a table's edge reads y -1000, as Windows has it (thousandths of the earth's pull).
// kNoTurn: lying flat, between two directions, or being moved.
static inline uint8_t
turn_wanted(int32_t x, int32_t y, int32_t z, uint32_t map)
{
	if (map & kMapSwap) {
		const int32_t t = x;
		x = y;
		y = t;
	}
	if (map & kMapX) {
		x = -x;
	}
	if (map & kMapY) {
		y = -y;
	}
	const int64_t flat = (int64_t)x * x + (int64_t)y * y, all = flat + (int64_t)z * z;
	if (all < 700 * 700 || all > 1300 * 1300 || flat < 420 * 420) {        // 420: about 25 degrees from lying flat
		return kNoTurn;
	}
	const int64_t a = x < 0 ? -(int64_t)x : x, b = y < 0 ? -(int64_t)y : y;
	if (b * 10 > a * 14) {                  // within about 35 degrees of the direction
		return y < 0 ? kUpright : kTurn180;
	}
	if (a * 10 > b * 14) {                  // the edge that is down: right, or left
		return x > 0 ? kTurn90 : kTurn270;
	}
	return kNoTurn;
}

struct TurnRule { uint8_t seen; uint32_t held; };

// One reading: the turn to ask for, once the same direction was held long enough; else kNoTurn.
static inline uint8_t
turn_steady(TurnRule *r, uint8_t wanted, uint32_t passed, uint32_t enough)
{
	if (wanted != r->seen) {
		r->seen = wanted;
		r->held = 0;
		return kNoTurn;
	}
	if (r->held < enough) {
		r->held += passed;
	}
	return wanted != kNoTurn && r->held >= enough ? wanted : (uint8_t)kNoTurn;
}

static inline uint8_t
turn_of_degrees(uint32_t degrees)
{
	return degrees == 0 ? kUpright : degrees == 90 ? kTurn90 : degrees == 180 ? kTurn180 : degrees == 270 ? kTurn270 : kNoTurn;
}

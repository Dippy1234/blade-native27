// SPDX-License-Identifier: APSL-2.0
// The numbers of the turned sizes: 101 to 103 the panel's own dots turned by 90, 180, 270 degrees; 130 to 159 the larger desktops, ten for each turn.
#pragma once
#include <stdint.h>

static inline uint32_t turnedStep(int32_t mode)         // quarter turns: 0 upright
{
	return mode >= 101 && mode <= 103 ? (uint32_t)(mode - 100) : mode >= 130 && mode <= 159 ? (uint32_t)(mode - 120) / 10 : 0;
}
static inline int32_t turnedLarger(int32_t mode)        // which larger desktop; -1: the panel's own dots
{
	return mode >= 130 && mode <= 159 ? (mode - 120) % 10 : -1;
}
static inline uint32_t turnedBits(int32_t mode)         // as IOFBTransform has it
{
	const uint32_t step = turnedStep(mode);
	return step == 1 ? 0x30 : step == 2 ? 0x60 : step == 3 ? 0x50 : 0;
}
static inline int32_t turnedNumber(uint32_t bits, int32_t larger)
{
	const int32_t step = bits == 0x30 ? 1 : bits == 0x60 ? 2 : bits == 0x50 ? 3 : 0;
	return !step ? 100 : larger < 0 ? 100 + step : 120 + step * 10 + larger;
}

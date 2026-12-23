// SPDX-License-Identifier: GPL-2.0-only
// Which mode the Surface's controller should be in for a processor temperature. The numbers are the controller's own
// (Linux, surface_platform_profile.c): 1 normal, 2 battery saver, 3 better performance, 4 best performance.
#pragma once
#include <stdint.h>
enum { kFanNormal = 1, kFanSaver = 2, kFanMore = 3, kFanMost = 4 };
enum { kFanMoreAt = 58, kFanMostAt = 70, kFanMostUntil = 62, kFanMoreUntil = 50, kFanCalmTicks = 12 };

struct FanPolicy {
	uint32_t mode;          // wanted now
	uint32_t smooth;        // tenths of a degree; 0: nothing yet
	uint32_t calm;          // ticks in a row that were cool enough for less
};

// IA32_PACKAGE_THERM_STATUS counts down from the limit in MSR_TEMPERATURE_TARGET. 0: not believable.
static inline uint32_t
fanDegrees(uint64_t status, uint64_t target)
{
	const uint32_t limit = (uint32_t)(target >> 16) & 0xff, below = (uint32_t)(status >> 16) & 0x7f;
	return limit < 80 || limit > 115 || below + 10 > limit ? 0 : limit - below;
}

// Up at once, down one step after a minute of cool readings. Without a temperature: more air, to be safe.
static inline uint32_t
fanStep(FanPolicy &p, uint32_t degrees)
{
	if (degrees == 0) {
		p.smooth = p.calm = 0;
		return p.mode = p.mode == kFanMost ? kFanMost : kFanMore;
	}
	p.smooth = p.smooth == 0 ? degrees * 10 : (p.smooth * 3 + degrees * 10 + 2) / 4;
	const uint32_t t = p.smooth / 10;
	if (t >= kFanMostAt) {
		p.mode = kFanMost;
	} else if (t >= kFanMoreAt && p.mode != kFanMost) {
		p.mode = kFanMore;
	}
	const bool cool = (p.mode == kFanMost && t < kFanMostUntil) || (p.mode == kFanMore && t < kFanMoreUntil);
	p.calm = cool ? p.calm + 1 : 0;
	if (p.calm >= kFanCalmTicks) {
		p.mode = p.mode == kFanMost ? kFanMore : kFanNormal;
		p.calm = 0;
	}
	return p.mode;
}

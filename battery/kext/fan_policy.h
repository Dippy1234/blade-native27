// SPDX-License-Identifier: GPL-2.0-only
// Which mode the Surface's controller should be in for a processor temperature. The numbers are the controller's own
// (Linux, surface_platform_profile.c): 1 normal, 2 battery saver, 3 better performance, 4 best performance.
#pragma once
#include <stdint.h>
enum { kFanNormal = 1, kFanSaver = 2, kFanMore = 3, kFanMost = 4 };
// The processor's limit is 100 degrees. The strongest mode (about 7,000 turns) is for heat that stays: a mean of 78, 72 for half a minute, 90 twice in a row, or 97 once.
// 90 once is only more air: at every login some thirty programs start together, and one such moment (91) meant a minute at full speed (26 December).
// More air from 64 until 57: at rest the processor is at 48 to 50, and with 58 and 50 the fan stayed up for good (26 December).
// Until 24 December one reading of 70 was enough, and every start ran at full speed for minutes.
enum { kFanMoreAt = 64, kFanLongAt = 72, kFanMostAt = 78, kFanSpike = 90, kFanAtOnce = 97, kFanMostUntil = 68, kFanMoreUntil = 57 };
enum { kFanLongTicks = 6, kFanMostCalm = 6, kFanCalmTicks = 12 };

struct FanPolicy {
	uint32_t mode;          // wanted now
	uint32_t smooth;        // tenths of a degree; 0: nothing yet
	uint32_t calm;          // ticks in a row that were cool enough for less
	uint32_t hot;           // ticks in a row at kFanLongAt or more
	uint32_t spikes;        // readings in a row at kFanSpike or more
};

// IA32_PACKAGE_THERM_STATUS counts down from the limit in MSR_TEMPERATURE_TARGET. 0: not believable.
static inline uint32_t
fanDegrees(uint64_t status, uint64_t target)
{
	const uint32_t limit = (uint32_t)(target >> 16) & 0xff, below = (uint32_t)(status >> 16) & 0x7f;
	return limit < 80 || limit > 115 || below + 10 > limit ? 0 : limit - below;
}

// Up by the rules above, down one step after half a minute (from the strongest) or a minute of cool readings. Without a temperature: more air, to be safe.
static inline uint32_t
fanStep(FanPolicy &p, uint32_t degrees)
{
	if (degrees == 0) {
		p.smooth = p.calm = p.hot = p.spikes = 0;
		return p.mode = p.mode == kFanMost ? kFanMost : kFanMore;
	}
	const bool first = p.smooth == 0;               // one reading says little: not enough for the strongest mode
	p.smooth = first ? degrees * 10 : (p.smooth * 3 + degrees * 10 + 2) / 4;
	const uint32_t t = p.smooth / 10;
	p.hot = t >= kFanLongAt ? p.hot + 1 : 0;
	p.spikes = degrees >= kFanSpike ? p.spikes + 1 : 0;
	if (degrees >= kFanAtOnce || p.spikes >= 2 || (t >= kFanMostAt && !first) || p.hot >= kFanLongTicks) {
		p.mode = kFanMost;
	} else if ((t >= kFanMoreAt || p.spikes) && p.mode != kFanMost) {
		p.mode = kFanMore;
	}
	const bool cool = (p.mode == kFanMost && t < kFanMostUntil) || (p.mode == kFanMore && t < kFanMoreUntil);
	p.calm = cool ? p.calm + 1 : 0;
	if (p.calm >= (p.mode == kFanMost ? kFanMostCalm : kFanCalmTicks)) {
		p.mode = p.mode == kFanMost ? kFanMore : kFanNormal;
		p.calm = 0;
	}
	return p.mode;
}

// The lid is closed and no screen is lit: the owner wants silence within 15 seconds. The controller is told so (BladeFan.cpp) unless the laptop is warm:
// a bag is no place for a silent hot laptop. The controller keeps its own limits, and the processor its own.
enum { kQuietUntil = 58, kQuietAtOnce = 75, kQuietBelow = 50 };         // begins below 50 now, ends at a mean of 58 or one reading of 75
static inline bool
fanQuiet(bool quiet, bool shut, uint32_t degrees, uint32_t smooth)
{
	const uint32_t t = smooth / 10;
	if (!shut || degrees == 0 || degrees >= kQuietAtOnce) {
		return false;
	}
	return t < kQuietUntil && (quiet || degrees < kQuietBelow);
}

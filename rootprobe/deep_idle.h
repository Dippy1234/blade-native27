// Deeper rest for an idle processor. XNU leaves it to a driver this Mac does not have (X86PlatformPlugin) and otherwise only halts: C1.
// Levels: 0 halt, 1 C1E, 2 C6, 3 C8, 4 C10; numbers for MWAIT and the shortest worthwhile pause as in Linux' intel_idle for Tiger Lake.
// Shared with tests/deep_idle.c.
#pragma once
#include <stdint.h>

enum { BLADE_IDLE_LEVELS = 5 };
struct blade_rest { uint32_t hint; uint32_t microseconds; };
static const struct blade_rest blade_rests[BLADE_IDLE_LEVELS] = { {0, 0}, {0x01, 20}, {0x20, 600}, {0x40, 2000}, {0x60, 5000} };

// The deepest level allowed whose pause is worth it, for the time to the next timer.
static inline unsigned
blade_rest_for(unsigned allowed, uint64_t nanoseconds)
{
	unsigned level = allowed < BLADE_IDLE_LEVELS ? allowed : 0;

	while (level && nanoseconds < blade_rests[level].microseconds * 1000ULL) {
		level--;
	}
	return level;
}

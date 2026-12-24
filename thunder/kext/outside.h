// SPDX-License-Identifier: MIT
// What the outside monitor's light (BladeThunder: outside.inc) offers to its screen for macOS (BladeMetal: BladeOutside.cpp, outside_show.inc).
// Asked for by callPlatformFunction("BladeOutsideCalls") of the service named "blade-outside".
#pragma once
#include <stdint.h>
#include "light_words.h"

struct BladeOutsideScreen {
	LightTiming timing;
	uint32_t row;                           // bytes from one line of the picture to the next
	uint32_t wide_mm, high_mm;
	uint8_t edid[128];                      // without the monitor's serial number
};

struct BladeOutsideCalls {
	uint32_t number;                                                        // 0 or 1, the first word for each of these
	bool (*screen)(uint32_t number, BladeOutsideScreen *to);                                 // false: no monitor is lit
	uint8_t *(*begin)(uint32_t number, uint32_t across, uint32_t down, uint32_t *row);       // a picture nobody sees, or null. Then always end().
	void (*end)(uint32_t number, bool show);
	uint64_t (*until)(uint32_t number, uint64_t period_ns, bool raw);                        // ns until the next refresh; 0: not known
	void (*rest)(uint32_t number, bool dark);
	// macOS's own picture on the screen, without a copy (outside.inc). `memory` is an IOMemoryDescriptor; its lines must have left the processor's cache.
	// False: not possible, use begin() and end(). Until settled() says so, the picture before it is still on the screen.
	bool (*direct)(uint32_t number, void *memory, uint64_t base, uint32_t across, uint32_t down, uint64_t row);
	bool (*settled)(uint32_t number);
	void (*home)(uint32_t number);                                                           // back to a picture of our own, macOS's are let go
	void (*listen)(uint32_t number, void (*changed)(void *who), void *who);                  // told when a monitor comes or goes
	uint64_t window;                        // an address range for programs that insist on drawing straight on a screen: it goes nowhere
	uint32_t window_size;
};

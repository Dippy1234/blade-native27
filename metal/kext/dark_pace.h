// SPDX-License-Identifier: APSL-2.0
// While the laptop's screen is dark each picture waits until `pause` ms after the last one. In short steps: lit again, it goes on at once.
#pragma once
#include <stdint.h>

enum { DARK_STEP = 20 };
// ms to wait before asking again; 0: go on. since: ms since the last picture that was let through. outside: a monitor on the dock is in use, which shares macOS's thread.
static inline uint32_t
bladeDarkWait(uint32_t pause, uint64_t since, bool outside, bool closed)
{
	if (!pause || outside || closed || since >= pause) return 0;
	return pause - since < DARK_STEP ? (uint32_t)(pause - since) : DARK_STEP;
}

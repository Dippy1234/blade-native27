// SPDX-License-Identifier: APSL-2.0
// How long one refresh of a turned screen takes. Programs must not see a detailed timing with a turned size (IOGraphicsLib would strike it off), but
// without one IOFramebuffer does not know the refresh: CoreDisplay then takes 33.3 ms, or what was measured between two refresh signals that
// WindowServer switches off and on (16.7), and macOS drew 30 or 60 pictures a second instead of 120 (seen on the laptop, 2026-12-27).
#pragma once
#include <IOKit/graphics/IOFramebufferShared.h>
#include <IOKit/graphics/IOGraphicsTypes.h>
#include <pexpert/pexpert.h>

// A size with this flag gets two pictures from CoreDisplay (Display::GetNextSurface: 3 ^ flag), one without it three. With two, WindowServer can begin a
// picture only when the last has replaced the one before on the screen, and misses about every second refresh (53 to 75 of 120, 2026-12-27).
// Only for sizes of exactly the screen's dots: a larger one without the flag comes to us unshrunk, for a display that shrinks by itself; ours showed
// nothing then (0 pictures a second, 2026-12-28).
// The old way: blade-pictures=2, and in Diagnose Mode (-v).
static inline uint32_t
bladeBacked(void)
{
	uint32_t pictures = 3;
	char word[8];
	PE_parse_boot_argn("blade-pictures", &pictures, sizeof(pictures));
	return pictures == 2 || PE_parse_boot_argn("-v", word, sizeof(word)) ? kDisplayModeAcceleratorBackedFlag : 0;
}

// IOFramebuffer sets itself up for a size by asking for its pixels and then its timing, on one thread; a program's question is for the size's
// information and then its timing. Only the first gets a timing. Any other order: none, as before.
struct TimingAsker {
	thread_t pixelsBy;
	IODisplayModeID pixelsOf;
	void pixels(IODisplayModeID mode) { pixelsOf = mode; pixelsBy = current_thread(); }
	void information() { if (pixelsBy == current_thread()) pixelsBy = nullptr; }        // another program's question changes nothing
	bool setup(IODisplayModeID mode)
	{
		const bool is = pixelsBy == current_thread() && pixelsOf == mode;
		pixelsBy = nullptr;
		return is;
	}
};

// Second way, should the first not work: the time goes into the words that IOFramebuffer shares with WindowServer.
static inline bool
bladeTellRefresh(StdFBShmem_t *shared, uint64_t delta)
{
	if (!shared || !delta || shared->version != kIOFBCurrentShmemVersion ||
	    shared->structSize < (int)(offsetof(StdFBShmem_t, vblDeltaReal) + sizeof(shared->vblDeltaReal))) return false;
	const uint64_t is = shared->vblDelta;
	if (is > delta - delta / 20 && is < delta + delta / 20) return true;
	shared->vblDelta = delta;
	shared->vblDeltaReal = delta;
	return true;
}

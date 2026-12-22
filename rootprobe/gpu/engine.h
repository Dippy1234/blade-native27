// Tiger Lake's render engine for BladeGPU: the settings it needs before real work, and the commands around each list.
// Values: Intel's Tiger Lake programmer's reference and what Arch's i915 module sets on this very chip. Shared with the tests.
#pragma once
#include "../gpu_context.h"

enum { GPU_BASE = 0x2000 };

struct gpu_setting { uint32_t at, clear, set; };                        // clear and set: read first, then change these bits
static const struct gpu_setting gpu_settings[] = {
	// Page attributes: 0 cached, 1 write-combined, 2 write-through, 3 not cached, the rest cached.
	{0x4800, ~0u, 3}, {0x4804, ~0u, 1}, {0x4808, ~0u, 2}, {0x480c, ~0u, 0}, {0x4810, ~0u, 3}, {0x4814, ~0u, 3}, {0x4818, ~0u, 3}, {0x481c, ~0u, 3},
	// The chip's known faults: clock gating, then the render engine. The upper half of most says which bits change.
	{0x9550, 0x200, 0x200}, {0x9424, 2, 0},
	{0x20ec, ~0u, GPU_MASKED_ON(0x2)}, {0x2050, ~0u, GPU_MASKED_ON(0x1080)}, {0x20e0, ~0u, GPU_MASKED_ON(0x4000)},
	{0x20a0, 0x80000, 0x80000}, {0xe4f4, ~0u, GPU_MASKED_ON(0x4100)}, {0xe18c, ~0u, GPU_MASKED_ON(0x8000)}, {0xe48c, ~0u, GPU_MASKED_ON(0x200)},
	// Commands are read with cache setting 3.
	{0x20c4, ~0u, 0x3fff0306},
	// Registers a program's own list may touch: counters (read only), then three it needs for its own work-arounds.
	{0x24d0, ~0u, 0x10002349}, {0x24d4, ~0u, 0x7010}, {0x24d8, ~0u, 0x7018}, {0x24dc, ~0u, 0x7304},
	{0x24e0, ~0u, 0x2094}, {0x24e4, ~0u, 0x2094}, {0x24e8, ~0u, 0x2094}, {0x24ec, ~0u, 0x2094}, {0x24f0, ~0u, 0x2094}, {0x24f4, ~0u, 0x2094},
	{0x24f8, ~0u, 0x2094}, {0x24fc, ~0u, 0x2094},
};

// Cache settings by number, the last-level and the graphics' own cache. Unlisted ones are like 1. Not Linux': 61, for pictures
// on their way to the screen, stays in the last-level cache, as the processor and our copy to the screen both look there.
struct gpu_cache { uint8_t number; uint32_t last; uint16_t own; };
static const struct gpu_cache gpu_caches[] = {
	{2, 0x37, 0x30}, {3, 0x5, 0x10}, {4, 0x5, 0x30}, {5, 0x37, 0x10}, {6, 0x17, 0x10}, {7, 0x17, 0x30}, {8, 0x27, 0x10}, {9, 0x27, 0x30},
	{10, 0x77, 0x10}, {11, 0x77, 0x30}, {12, 0x57, 0x10}, {13, 0x57, 0x30}, {14, 0x67, 0x10}, {15, 0x67, 0x30}, {16, 0x4005, 0x10},
	{17, 0x4005, 0x30}, {18, 0x60037, 0x30}, {19, 0x737, 0x30}, {20, 0x337, 0x30}, {21, 0x137, 0x30}, {22, 0x3b7, 0x30}, {23, 0x7b7, 0x30},
	{48, 0x37, 0x30}, {49, 0x5, 0x30}, {50, 0x37, 0x10}, {51, 0x5, 0x10}, {60, 0x37, 0x10}, {61, 0x37, 0x30}, {62, 0x37, 0x10}, {63, 0x37, 0x10},
};

static inline void
gpu_cache_tables(uint32_t last[64], uint32_t own[32])
{
	uint16_t half[64];

	for (int i = 0; i < 64; i++) {
		last[i] = 0;
		half[i] = 0x10;
	}
	for (unsigned i = 0; i < sizeof(gpu_caches) / sizeof(gpu_caches[0]); i++) {
		last[gpu_caches[i].number] = gpu_caches[i].last;
		half[gpu_caches[i].number] = gpu_caches[i].own;
	}
	for (int i = 0; i < 32; i++) {
		own[i] = half[2 * i] | (uint32_t)half[2 * i + 1] << 16;
	}
}

// One list: forget old contents of the caches and translations, the context's own settings if it is new, run, write everything
// back, then store `fence` (64 bits) at `result`. `result` + 64 is scratch. Both global. Returns words, always even.
enum { GPU_RUN_MOST = 96 };
static inline uint32_t
gpu_run(uint32_t *to, uint64_t list, uint32_t result, uint64_t fence, bool fresh, uint32_t early_depth)
{
	const uint32_t settings[][2] = {
		{0x7304, GPU_MASKED_ON(0x200)}, {0x2580, 6u << 16 | 2}, {0x6604, 0xe0040000}, {0x7018, GPU_MASKED_ON(0x2000)},
		{0x7300, GPU_MASKED_ON(0x40)}, {0x5584, early_depth | 0x20},
	};
	uint32_t at = 0;

	to[at++] = 0x08u << 23 | 1;                             // arbitration on
	to[at++] = 0x05u << 23 | 1u << 8 | 1;                   // do not read ahead past what follows
	to[at++] = 0x7a000004;
	to[at++] = 0x20144c1c | 1u << 24;                       // forget: commands, translations, shaders, textures, vertices, constants, state
	to[at++] = result + 64;
	to[at++] = 0;
	to[at++] = 0;
	to[at++] = 0;
	to[at++] = 0x11020001;                                  // forget the compression map, and wait for it
	to[at++] = 0x4208;
	to[at++] = 1;
	to[at++] = 0x0e01c003;
	to[at++] = 0;
	to[at++] = 0x4208;
	to[at++] = 0;
	to[at++] = 0;
	to[at++] = 0x05u << 23 | 1u << 8;
	if (fresh) {
		to[at++] = 0x22u << 23 | (2 * 6 - 1);
		for (int i = 0; i < 6; i++) {
			to[at++] = settings[i][0];
			to[at++] = settings[i][1];
		}
	}
	to[at++] = 0x31u << 23 | 1u << 8 | 1;
	to[at++] = (uint32_t)list;
	to[at++] = (uint32_t)(list >> 32);
	to[at++] = 0x7a000204;
	to[at++] = 0x181070a1 | 1u << 24;                       // write back: tiles, L3, colours, depth, data; wait; store
	to[at++] = result;
	to[at++] = 0;
	to[at++] = (uint32_t)fence;
	to[at++] = (uint32_t)(fence >> 32);
	to[at++] = 0x08u << 23 | 1;
	if (at & 1) {
		to[at++] = 0;
	}
	return at;
}

// ---- the video engine (first decoder box): numbers from Linux 6.12's i915 (intel_gt_regs.h, intel_engine_regs.h, gen8_engine_cs.c)
enum {
	GPU_VIDEO_BASE = 0x1c0000, GPU_VIDEO_WAKE = 0xa540, GPU_VIDEO_AWAKE = 0xd50, GPU_VIDEO_FUSE = 0x9140, GPU_VIDEO_RESET = 1 << 5,
	GPU_SCALER_RESET = 1 << 17, GPU_VIDEO_AUX = 0x4218
};

// Its own settings, from its base. The first is one of the chip's known faults (Wa_14011060649), the second reads commands cached.
static const struct gpu_setting gpu_video_settings[] = {
	{0x3f10, 1u << 22, 1u << 22}, {0xc4, ~0u, 0x3fff0306}, {0x98, ~0u, 0xffffffff}, {0x29c, ~0u, GPU_MASKED_ON(1u << 3)},
	{0x9c, ~0u, GPU_MASKED_OFF(1u << 8)},
};

// One list on the video engine: forget old translations and contents, run, write everything back, then store `fence` at `result`.
// No 3D commands exist here. `list` 0: nothing to run. `result` + 64 is scratch. Both global. Returns words, always even.
static inline uint32_t
gpu_run_video(uint32_t *to, uint64_t list, uint32_t result, uint64_t fence)
{
	uint32_t at = 0;

	to[at++] = 0x08u << 23 | 1;                             // arbitration on
	to[at++] = 0x05u << 23 | 1u << 8 | 1;                   // do not read ahead past what follows
	to[at++] = 0x26u << 23 | 1u << 18 | 1u << 14 | 1u << 7 | 2;     // forget: translations, video caches
	to[at++] = (result + 64) | 4;
	to[at++] = 0;
	to[at++] = 0;
	to[at++] = 0x11020001;                                  // forget the compression map, and wait for it
	to[at++] = GPU_VIDEO_AUX;
	to[at++] = 1;
	to[at++] = 0x0e01c003;
	to[at++] = 0;
	to[at++] = GPU_VIDEO_AUX;
	to[at++] = 0;
	to[at++] = 0;
	to[at++] = 0x05u << 23 | 1u << 8;
	if (list) {
		to[at++] = 0x31u << 23 | 1u << 8 | 1;
		to[at++] = (uint32_t)list;
		to[at++] = (uint32_t)(list >> 32);
	}
	to[at++] = 0x26u << 23 | 2;                             // wait for the work and write it back
	to[at++] = 0;
	to[at++] = 0;
	to[at++] = 0;
	to[at++] = 0x20u << 23 | 1u << 22 | 2;                  // the upper half first: the lower one says that it is done
	to[at++] = result + 4;
	to[at++] = 0;
	to[at++] = (uint32_t)(fence >> 32);
	to[at++] = 0x26u << 23 | 1u << 14 | 2;
	to[at++] = result | 4;
	to[at++] = 0;
	to[at++] = (uint32_t)fence;
	to[at++] = 0x08u << 23 | 1;
	if (at & 1) {
		to[at++] = 0;
	}
	return at;
}

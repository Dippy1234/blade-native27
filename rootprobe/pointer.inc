/*
 * The pointer on the chip's own cursor plane, so that it moves without a new picture of the desktop. Only next to the firmware's
 * one screen (2560x1440 on the Blade, 2400x1600 on the Surface), left as found; it takes part of the screen buffer that the firmware left free. These are the only
 * display registers we write. boot-arg: blade-pointer=0 leaves the pointer to WindowServer's pictures.
 */
#include "gpu/pointer.h"

struct blade_pointer_calls {
	bool (*picture)(const uint32_t *pixels, uint32_t width, uint32_t height);
	void (*place)(int32_t x, int32_t y, bool visible);
};
enum : uint32_t { POINTER_AT = 0x70000000, POINTER_SLOTS = 4, POINTER_BUFFER = 0x3c0 };
static gpu_pages *blade_pointer_pages;
static uint32_t blade_pointer_slot, blade_pointer_side, blade_pointer_control, blade_pointer_width, blade_pointer_height;

// Both are called one at a time, under IOFramebuffer's pointer lock: they must not sleep.
static bool
blade_pointer_picture(const uint32_t *pixels, uint32_t width, uint32_t height)
{
	const uint32_t side = pointer_side(width, height);

	if (!side || !width || !height) {
		return false;
	}
	// Not the picture on the screen now, nor the one before it.
	blade_pointer_slot = (blade_pointer_slot + 1) % POINTER_SLOTS;
	uint8_t *to = blade_pointer_pages->at + blade_pointer_slot * POINTER_SLOT;
	pointer_picture((uint32_t *)(void *)to, side, pixels, width, height);
	blade_gpu_flush(to, side * side * 4);
	blade_pointer_side = side;
	return true;
}

static bool blade_planes_off;                   // screen_rest.inc
static uint32_t blade_planes_control;

static void
blade_pointer_place(int32_t x, int32_t y, bool visible)
{
	blade_gpu &g = blade_gpu_chip;
	const bool seen = visible && blade_pointer_side && pointer_seen(x, y, (int32_t)blade_pointer_side, (int32_t)blade_pointer_width, (int32_t)blade_pointer_height);
	const uint32_t control = seen ? pointer_mode(blade_pointer_side) : 0;

	if (blade_planes_off) {                 // the dark screen reads nothing (screen_rest.inc); it shows this pointer when it is lit
		blade_pointer_control = control;
		if (seen) {
			g.write(0x70088, pointer_place(x, y));
		}
		return;
	}
	if (control != blade_pointer_control) {
		g.write(0x70080, control);
		blade_pointer_control = control;
	}
	if (seen) {
		g.write(0x70088, pointer_place(x, y));
	}
	g.write(0x70084, POINTER_AT + blade_pointer_slot * POINTER_SLOT);       // all of them count from the next refresh on
}

// After blade_gpu_start().
static bool
blade_pointer_start(blade_pointer_calls *calls)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t wanted = 1;

	PE_parse_boot_argn("blade-pointer", &wanted, sizeof(wanted));
	if (!wanted) {
		return false;
	}
	const uint32_t size = g.read(0x6001c);
	blade_pointer_width = (size >> 16 & 0x1fff) + 1;
	blade_pointer_height = (size & 0x1fff) + 1;
	bool fits = (g.read(0x70180) >> 31) && blade_pointer_width >= 640 && blade_pointer_height >= 480 && !g.read(0x70080) &&
	    (g.read(0x7027c) >> 16 & 0x7ff) < POINTER_BUFFER && !g.read(0x7037c) && !g.read(0x7047c) && (g.read(0x45008) >> 30 & 1);
	for (uint32_t pipe = 1; pipe < 4; pipe++) {
		fits = fits && !(g.read(0x70008 + pipe * 0x1000) >> 31);
	}
	if (!fits) {
		blade_say("blade-pointer: not the screen it knows (%#x %#x %#x), left alone\n", size, g.read(0x7027c), g.read(0x45008));
		return false;
	}
	blade_pointer_pages = gpu_pages_make(POINTER_SLOTS * POINTER_SLOT);     // kept
	if (!blade_pointer_pages) {
		return false;
	}
	blade_gpu_flush(blade_pointer_pages->at, blade_pointer_pages->size);
	blade_gpu_global(POINTER_AT, blade_pointer_pages);
	for (uint32_t i = 0; i < 168; i++) {                                    // the chip reads a little ahead
		*g.table(POINTER_AT + POINTER_SLOTS * POINTER_SLOT + i * 4096) = gpu_scratch[0].physical | 1;
	}
	g.write(0x7017c, 0x3ffu << 16 | POINTER_BUFFER);                        // its part of the screen buffer: 64 blocks
	g.write(0x70140, 1u << 31 | 7u << 14 | 20);                             // refill below 20 blocks, 7 lines
	g.write(0x70084, POINTER_AT);
	calls->picture = blade_pointer_picture;
	calls->place = blade_pointer_place;
	blade_say("blade-pointer: ready, self refresh %#x %#x, buffer %#x mark %#x\n", g.read(0x60800), g.read(0x60900), g.read(0x7017c),
	    g.read(0x70140));
	return true;
}

// Hardware Pipe A scanline VBlank sync (PIPE_DSL 0x70000, VTOTAL_A 0x6000c). boot-arg: blade-hw-vbl=0 disables it.
static uint32_t blade_vbl_active, blade_vbl_total;

static uint64_t
blade_vbl_until_ns(uint64_t period_ns, bool raw)
{
	if (!blade_vbl_total || !blade_gpu_chip.regs) {
		return 0;
	}
	const uint32_t dsl = blade_gpu_chip.read(0x70000) & 0x1fffu;
	if (dsl >= blade_vbl_total) {
		return 0;
	}
	const uint32_t rem_lines = dsl < blade_vbl_active ? (blade_vbl_active - dsl) : (blade_vbl_total - dsl + blade_vbl_active);
	uint64_t rem_ns = (uint64_t)rem_lines * period_ns / blade_vbl_total;
	if (!raw && rem_ns < 1000000ULL) {
		rem_ns += period_ns;
	}
	return rem_ns;
}

static bool
blade_vbl_start(uint64_t (**fn)(uint64_t, bool))
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t wanted = 1;

	PE_parse_boot_argn("blade-hw-vbl", &wanted, sizeof(wanted));
	if (!wanted || !g.regs || !(g.read(0x70008) >> 31)) {
		return false;
	}
	const uint32_t vtot = g.read(0x6000c);
	const uint32_t active = (vtot & 0x1fffu) + 1;
	const uint32_t total = ((vtot >> 16) & 0x1fffu) + 1;
	const uint32_t dsl = g.read(0x70000) & 0x1fffu;
	if (active < 480 || total <= active || total > 8192 || dsl >= total) {
		blade_say("blade-vbl: skipped (%u/%u dsl %u)\n", active, total, dsl);
		return false;
	}
	blade_vbl_active = active;
	blade_vbl_total = total;
	*fn = blade_vbl_until_ns;
	blade_say("blade-vbl: synced to Pipe A (%u/%u lines)\n", active, total);
	return true;
}

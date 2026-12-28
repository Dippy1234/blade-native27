/*
 * A trial: may the screen's chip itself rest while the screen is dark? Its firmware (gpu/dmc.h; never part of this kernel, root hands the file over) is
 * loaded, then the chip is allowed its deep states DC5 and DC6, and the supplies of the pipes B to D go off. The chip decides by itself whether it
 * enters them; its counters tell. Only while the screen is dark, under the backlight's lock; blade_screen_power() ends it before it does anything else.
 * Order and numbers: Linux 6.12, i915 display/intel_dmc.c, intel_display_power_well.c, intel_display_power_map.c.
 */
#include "gpu/dmc.h"
#include "screen_off.inc"
enum : uint32_t { DEEP_STATE = 0x45504, DEEP_DEBUG = 0x45520, DEEP_COUNT_5 = 0x101084, DEEP_COUNT_6 = 0x101088, DEEP_WELLS = 0x45400,
	DEEP_WELLS_345 = 0x2a0, DEEP_WELLS_ON_345 = 0x150, DEEP_ALLOW = 1, DEEP_SUPPLIES = 2, DEEP_OFF = 4, DEEP_LOADED = 1u << 8, DEEP_FAILED = 1u << 9, DEEP_BLACK = 1u << 10, DEEP_WORDS = 56 };
static uint8_t blade_deep_file[DMC_FILE_MOST];
static uint32_t blade_deep_size, blade_deep_now, blade_deep_flags, blade_deep_wrong, blade_deep_wells[2], blade_deep_changed;
static const uint32_t blade_deep_watch[] = { 0x46000, 0x46070, 0x45008, 0x44fe8, 0x60400, 0x70008, 0x64000, 0xc7204 };  // speed, its clock, buffer, transcoder, pipe, port, panel
enum : uint32_t { DEEP_WATCH = sizeof(blade_deep_watch) / 4 };
static uint32_t blade_deep_before[DEEP_WATCH], blade_deep_panel[4];

static bool
blade_deep_allow(uint32_t state)
{
	blade_gpu &g = blade_gpu_chip;
	const uint32_t want = (g.read(DEEP_STATE) & ~3u) | state;
	uint32_t same = 0;

	for (uint32_t i = 0; i < 100 && same < 6; i++) {                // "disabling the dc6 state sometimes doesn't stick"
		if (!i || g.read(DEEP_STATE) != want) {
			g.write(DEEP_STATE, want);
			same = 0;
		} else {
			same++;
		}
	}
	return same >= 6;
}

static bool
blade_deep_wells_are(uint32_t mask, uint32_t want)
{
	for (uint32_t i = 0; i < 200; i++) {
		if ((blade_gpu_chip.read(DEEP_WELLS + 4) & mask) == want) {
			return true;
		}
		IODelay(5);
	}
	return false;
}

// Back to how it was. The lock is held, or the kernel has crashed.
static void
blade_deep_end(void)
{
	blade_gpu &g = blade_gpu_chip;

	if (!blade_deep_now) {
		if (blade_off.off && blade_off_back()) {        // it did not come back the last time: every key is another try
			blade_deep_flags &= ~DEEP_BLACK;
		}
		return;
	}
	bool well = blade_deep_allow(0);
	if (blade_deep_now & DEEP_SUPPLIES) {
		for (uint32_t bit = 0x20; bit & DEEP_WELLS_345; bit <<= 2) {          // 3, 4, 5: each stands on the one before
			for (uint32_t i = 0; i < 2; i++) {
				g.write(DEEP_WELLS + i * 4, g.read(DEEP_WELLS + i * 4) | (blade_deep_wells[i] & bit));
			}
			if ((blade_deep_wells[0] | blade_deep_wells[1]) & bit) {
				well = blade_deep_wells_are(bit >> 1, bit >> 1) && well;
			}
		}
	}
	if ((blade_deep_now & DEEP_OFF) && !blade_off_back()) {
		blade_deep_flags |= DEEP_BLACK;         // three tries: only a restart helps
		well = false;
	}
	blade_deep_now = 0;
	for (uint32_t i = 0; i < DEEP_WATCH; i++) {
		blade_deep_changed |= (g.read(blade_deep_watch[i]) != blade_deep_before[i]) << i;
	}
	if (!well) {
		blade_deep_flags |= DEEP_FAILED;
	}
}

static bool
blade_deep_load(void)
{
	blade_gpu &g = blade_gpu_chip;
	static dmc_program p;

	if (blade_deep_flags & DEEP_LOADED) {
		return true;
	}
	if (!blade_deep_size || !dmc_read(blade_deep_file, blade_deep_size, &p)) {
		return false;
	}
	for (uint32_t i = 0; i < DMC_EVENTS; i++) {
		g.write(DMC_EVENT + i * 4, DMC_EVENT_NEVER);
		g.write(DMC_HANDLER + i * 4, 0);
	}
	for (uint32_t i = 0; i < p.words; i++) {
		g.write(p.place + i * 4, dmc_word(blade_deep_file, p.at + i * 4));
	}
	blade_deep_wrong = 0;
	for (uint32_t i = 0; i < p.words; i++) {
		blade_deep_wrong += g.read(p.place + i * 4) != dmc_word(blade_deep_file, p.at + i * 4);
	}
	if (blade_deep_wrong) {
		return false;                           // nothing calls it yet: it stays without effect
	}
	for (uint32_t i = 0; i < p.settings; i++) {
		g.write(p.where[i], p.what[i]);
	}
	g.write(DEEP_DEBUG, g.read(DEEP_DEBUG) | 3);
	blade_deep_flags |= DEEP_LOADED;
	return true;
}

extern "C" int blade_screen_deep_file(const uint8_t *file, uint32_t size);
extern "C" int
blade_screen_deep_file(const uint8_t *file, uint32_t size)
{
	static dmc_program p;
	int error = 0;

	if (!blade_bl_lock) {
		return ENOTSUP;
	}
	IOLockLock(blade_bl_lock);
	if (blade_deep_size || blade_deep_now) {
		error = blade_deep_size == size && !memcmp(blade_deep_file, file, size) ? 0 : EBUSY;
	} else if (!dmc_read(file, size, &p)) {
		error = EINVAL;
	} else {
		memcpy(blade_deep_file, file, size);
		blade_deep_size = size;
	}
	IOLockUnlock(blade_bl_lock);
	return error;
}

// 0: as before; 1: DC5 and DC6 allowed; 3: and the supplies 3 to 5 off; 7: and the screen really off (screen_off.inc)
extern "C" int blade_screen_deep_ask(uint32_t level);
extern "C" int
blade_screen_deep_ask(uint32_t level)
{
	blade_gpu &g = blade_gpu_chip;
	int error = 0;

	if (!blade_bl_lock || !g.regs) {
		return ENOTSUP;
	}
	if (level != 0 && level != DEEP_ALLOW && level != (DEEP_ALLOW | DEEP_SUPPLIES) &&
	    level != (DEEP_ALLOW | DEEP_SUPPLIES | DEEP_OFF)) {
		return EINVAL;
	}
	IOLockLock(blade_bl_lock);
	blade_screen_deep_stop = blade_deep_end;
	blade_deep_end();
	if (level) {
		if (!blade_bl_dark || !blade_planes_off || (blade_deep_flags & DEEP_FAILED) || (g.read(0x71008) | g.read(0x72008) | g.read(0x73008)) >> 31) {
			error = EBUSY;                  // lit, or an outside monitor
		} else {
			if (!blade_dpcd_read_locked(0x70, (uint8_t *)&blade_deep_panel[0], 4) || !blade_dpcd_read_locked(0x700, (uint8_t *)&blade_deep_panel[1], 4)) {
				blade_deep_panel[0] = 0xffffffff;       // can the panel show a picture by itself (the next step)?
			}
			(void)blade_dpcd_read_locked(0x170, (uint8_t *)&blade_deep_panel[2], 1);
			(void)blade_dpcd_read_locked(0, (uint8_t *)&blade_deep_panel[3], 4);
			if (!blade_deep_load()) {
				error = EIO;
			}
		}
	}
	if (level && !error) {
		for (uint32_t i = 0; i < DEEP_WATCH; i++) {
			blade_deep_before[i] = g.read(blade_deep_watch[i]);
		}
		blade_deep_now = level;
		const bool off = !(level & DEEP_OFF) || blade_off_go();
		if (level & DEEP_SUPPLIES) {
			blade_deep_wells[0] = g.read(DEEP_WELLS);
			blade_deep_wells[1] = g.read(DEEP_WELLS + 4);
			for (uint32_t bit = 0x200; bit >= 0x20; bit >>= 2) {
				g.write(DEEP_WELLS, g.read(DEEP_WELLS) & ~bit);
				g.write(DEEP_WELLS + 4, g.read(DEEP_WELLS + 4) & ~bit);
				(void)blade_deep_wells_are(bit >> 1, 0);
			}
		}
		if (!off || !blade_deep_allow(2)) {
			blade_deep_end();
			error = EIO;
		}
	}
	IOLockUnlock(blade_bl_lock);
	return error;
}

extern "C" void blade_screen_deep_look(uint32_t out[DEEP_WORDS]);
extern "C" void
blade_screen_deep_look(uint32_t out[DEEP_WORDS])
{
	blade_gpu &g = blade_gpu_chip;
	static const uint32_t places[] = { DEEP_STATE, DEEP_DEBUG, DEEP_COUNT_5, DEEP_COUNT_6, 0x101090, 0x45400, 0x45404, 0x45440, 0x45444, 0x45450, 0x45454,
		0x60800, 0x60840, 0x60900, 0x46430, 0x80000, 0x8f074, 0x8f034 };

	memset(out, 0, DEEP_WORDS * 4);
	if (!blade_bl_lock || !g.regs) {
		return;
	}
	IOLockLock(blade_bl_lock);
	out[0] = blade_deep_now | blade_deep_flags;
	out[1] = blade_deep_wrong;
	out[2] = blade_deep_changed;
	out[3] = blade_deep_size;
	memcpy(out + 4, blade_deep_panel, sizeof(blade_deep_panel));
	for (uint32_t i = 0; i < sizeof(places) / 4; i++) {
		out[8 + i] = g.read(places[i]);
	}
	for (uint32_t i = 0; i < DEEP_WATCH; i++) {
		out[32 + i] = g.read(blade_deep_watch[i]);
		out[40 + i] = blade_deep_before[i];
	}
	memcpy(out + 48, blade_off_said, sizeof(blade_off_said));
	IOLockUnlock(blade_bl_lock);
}

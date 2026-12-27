/*
 * The screen chip seems to run dry at the start of a refresh (owner's videos of 2026-12-21: a changing black, dashed strip at the top while
 * nothing on the desktop moved). It now refills earlier, and may not let the memory go into its slower-to-wake states: levels 1 to 5
 * are off, which costs some battery. The new marks count from the next page flip on. Registers written: 0x70240 to 0x70254 (the marks),
 * 0x70058 (the "ran dry" flag, cleared by writing it).
 * Measured the same evening: never dry in 6144 pictures while the strip still showed. So this only counts now; blade-supply=1 sets the marks.
 */
#include "gpu/supply.h"
static uint32_t blade_supply_dry, blade_supply_seen;
static bool blade_supply_on;
static volatile bool blade_supply_deep;         // the deeper levels are in
static uint32_t blade_supply_was[2 * SUPPLY_LEVELS + 2], blade_supply_khz, blade_supply_dry_then, blade_supply_times[SUPPLY_LEVELS], blade_supply_got;
static bool blade_supply_failed;
static void blade_supply_back(const char *why);

// At each page flip.
static void
blade_supply_check(void)
{
	if (!blade_supply_on) {
		return;
	}
	blade_supply_seen++;
	if (blade_gpu_chip.read(0x70058) >> 31) {
		blade_gpu_chip.write(0x70058, 1u << 31);
		blade_supply_dry++;
		if (!(blade_supply_dry & (blade_supply_dry - 1))) {
			blade_say("blade-supply: the screen ran dry before %u of %u pictures\n", blade_supply_dry, blade_supply_seen);
		}
		if (blade_supply_deep && blade_supply_dry - blade_supply_dry_then >= 2) {       // once can come from the change itself
			blade_supply_failed = true;
			blade_supply_back("the screen ran dry");
		}
	}
	if (blade_supply_seen % 2048 == 0) {
		blade_say("blade-supply: %u pictures, dry before %u\n", blade_supply_seen, blade_supply_dry);
	}
}

static void
blade_supply_start(uint32_t row_bytes)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t wanted = 0;

	PE_parse_boot_argn("blade-supply", &wanted, sizeof(wanted));
	const uint32_t now = g.read(0x70240), mark = supply_mark(now, g.read(0x7027c), row_bytes);
	blade_say("blade-supply: marks %#x %#x %#x %#x %#x %#x, sagv %#x, trans %#x, buffer %#x, slices %#x %#x, sleep %#x, self refresh %#x %#x, dry %#x\n",
	    now, g.read(0x70244), g.read(0x70248), g.read(0x7024c), g.read(0x70250), g.read(0x70254), g.read(0x70258), g.read(0x70268),
	    g.read(0x7027c), g.read(0x45008), g.read(0x44fe8), g.read(0x45504), g.read(0x60800), g.read(0x60900), g.read(0x70058));
	if (wanted && mark) {
		g.write(0x70240, mark);
		for (uint32_t level = 1; level < 6; level++) {          // 0x70258 is the mark for a change of memory speed: left alone
			g.write(0x70240 + level * 4, 0);
		}
	}
	g.write(0x70058, 1u << 31);
	blade_supply_on = true;
	blade_say("blade-supply: mark %#x, %s\n", g.read(0x70240), wanted && mark ? "refills earlier" : "left as it was");
}

/*
 * The deeper levels (debug.blade_screen_rest, idle_sysctl.c). The firmware and our pointer allowed only level 0, so the memory and with it
 * the whole package had to stay awake while the screen was on. The buffer is divided anew: 896 blocks for the picture, 128 for the pointer.
 * The picture's registers count from the next flip on, the pointer's from its next move; until both do, the chip stays at level 0.
 */
enum : uint32_t { SUPPLY_PICTURE = 896, SUPPLY_ALL = 1024 };

static bool
blade_supply_ask_chip(uint32_t which, uint32_t *answer)         // GEN9_PCODE_READ_MEM_LATENCY; changes nothing
{
	blade_gpu &g = blade_gpu_chip;

	if (g.read(0x138124) >> 31) {
		return false;
	}
	g.write(0x138128, which);
	g.write(0x13812c, 0);
	g.write(0x138124, 1u << 31 | 6);
	for (uint32_t i = 0; i < 2000; i++) {
		const uint32_t now = g.read(0x138124);
		if (!(now >> 31)) {
			*answer = g.read(0x138128);
			return !(now & 0xff);
		}
		IODelay(10);
	}
	return false;
}

static void
blade_supply_back(const char *why)
{
	blade_gpu &g = blade_gpu_chip;

	if (!blade_supply_deep) {
		return;
	}
	blade_supply_deep = false;
	for (uint32_t i = SUPPLY_LEVELS; i-- > 0;) {
		g.write(0x70240 + i * 4, blade_supply_was[i]);
		g.write(0x70140 + i * 4, blade_supply_was[SUPPLY_LEVELS + i]);
	}
	// The buffer as before too. Whichever of the two changes first, the parts never overlap.
	g.write(0x7027c, blade_supply_was[2 * SUPPLY_LEVELS]);
	g.write(0x7017c, blade_supply_was[2 * SUPPLY_LEVELS + 1]);
	blade_say("blade-supply: deeper levels off (%s), dry %u of %u\n", why, blade_supply_dry, blade_supply_seen);
}

// From the setting's own thread, or when the screen goes dark: a quarter of a second the first time.
static bool
blade_supply_deeper(void)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t low = 0, high = 0, plane[SUPPLY_LEVELS], pointer[SUPPLY_LEVELS];

	if (!blade_supply_on || blade_supply_failed || blade_supply_deep || !blade_pointer_pages) {
		return blade_supply_deep;
	}
	const uint32_t buffer = g.read(0x7027c), wide = g.read(0x60000), high_lines = g.read(0x6000c), size = g.read(0x6001c);
	const uint32_t width = (size >> 16 & 0x1fff) + 1;
	if (g.read(0x70180) != 0x84000008 || (buffer & 0xffff) || (buffer >> 16) >= SUPPLY_PICTURE || !(g.read(0x70240) >> 31) ||
	    !(g.read(0x45008) >> 30 & 1) || !blade_supply_ask_chip(0, &low) || !blade_supply_ask_chip(1, &high)) {
		blade_say("blade-supply: deeper levels: not as expected (plane %#x buffer %#x), left alone\n", g.read(0x70180), buffer);
		return false;
	}
	// How fast the dots go: 24 pictures, from edge to edge.
	const uint32_t first = blade_supply_khz ? 0 : g.read(0x70040);
	uint64_t start = 0, end = 0;
	for (uint32_t i = 0; i < 4000 && !end && !blade_supply_khz; i++) {
		const uint32_t n = g.read(0x70040) - first;
		if (!start && n >= 1) {
			start = gpu_now();
		} else if (n >= 25) {
			end = gpu_now();
		}
		IODelay(20);
		if (i % 16 == 15) {
			IOSleep(1);
		}
	}
	const uint32_t dots = (wide >> 16 & 0x1fff) + 1, lines = (high_lines >> 16 & 0x1fff) + 1, shown = (high_lines & 0x1fff) + 1;
	const uint32_t khz = blade_supply_khz ? blade_supply_khz : end > start ? (uint32_t)(24ULL * dots * lines * 1000000ULL / (end - start)) : 0;
	const supply_screen screen = { khz + khz / 25, dots, lines > shown ? lines - shown : 0 };       // four in a hundred more, to be safe
	supply_times(low, high, blade_supply_times);
	blade_supply_got = 0;
	for (uint32_t i = 0; i < SUPPLY_LEVELS; i++) {
		blade_supply_was[i] = g.read(0x70240 + i * 4);
		blade_supply_was[SUPPLY_LEVELS + i] = g.read(0x70140 + i * 4);
		plane[i] = supply_level(&screen, width, SUPPLY_PICTURE, blade_supply_times[i]);
		pointer[i] = supply_level(&screen, POINTER_SIDE, SUPPLY_ALL - SUPPLY_PICTURE, blade_supply_times[i]);
		if (i && (!plane[i] || !pointer[i] || i != blade_supply_got + 1)) {
			plane[i] = plane[i - 1] & ~(1u << 31);          // as Linux: an unused level repeats the one before it, switched off
			pointer[i] = pointer[i - 1] & ~(1u << 31);
		} else {
			blade_supply_got = i;
		}
	}
	blade_say("blade-supply: times %u %u %u %u %u %u us, %u kHz, %u of %u lines, deepest level %u, marks %#x %#x, pointer %#x %#x\n", blade_supply_times[0],
	    blade_supply_times[1], blade_supply_times[2], blade_supply_times[3], blade_supply_times[4], blade_supply_times[5], khz, shown, lines, blade_supply_got,
	    plane[1], plane[blade_supply_got], pointer[1], pointer[blade_supply_got]);
	if (khz < 50000 || khz > 1500000 || !blade_supply_got) {
		return false;
	}
	blade_supply_khz = khz;
	blade_supply_was[2 * SUPPLY_LEVELS] = buffer;
	blade_supply_was[2 * SUPPLY_LEVELS + 1] = g.read(0x7017c);
	blade_supply_dry_then = blade_supply_dry;
	g.write(0x7027c, (SUPPLY_PICTURE - 1) << 16);
	g.write(0x7017c, (SUPPLY_ALL - 1) << 16 | SUPPLY_PICTURE);
	blade_supply_deep = true;
	for (uint32_t i = 1; i < SUPPLY_LEVELS; i++) {                  // level 0 stays as the firmware set it
		g.write(0x70140 + i * 4, pointer[i]);
		g.write(0x70240 + i * 4, plane[i]);
	}
	return true;
}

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

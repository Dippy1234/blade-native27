/*
 * While the screen is dark (backlight.inc: lid closed, or asleep) the picture is still read from memory 120 times a second. Both planes off:
 * the screen's chip then shows black without reading anything. debug.blade_screen_rest 2.
 * 3, the boot argument blade-screen-rest: the same, and the deeper levels (supply.inc) only while it is dark. A lit screen keeps the firmware's marks.
 */
static bool blade_planes_wanted;
static uint32_t blade_planes_dark;
static unsigned int blade_screen_rest_asked;

static void
blade_planes(bool on)                           // under the backlight's lock
{
	blade_gpu &g = blade_gpu_chip;

	if (!on && blade_planes_wanted && !blade_planes_off && blade_flip_told && g.read(0x70180) == 0x84000008) {
		if (blade_screen_rest_asked == 3) {
			(void)blade_supply_deeper();    // the light is out already
		}
		blade_planes_control = g.read(0x70180);
		blade_planes_off = true;
		blade_planes_dark++;
		g.write(0x70080, 0);
		g.write(0x70084, 0);
		g.write(0x70180, 0);
		g.write(0x7019c, blade_flip_told);
	} else if (on && blade_planes_off) {
		blade_planes_off = false;
		if (blade_screen_rest_asked == 3) {
			blade_supply_back("lit again");  // counts together with the picture
		}
		g.write(0x70180, blade_planes_control);
		g.write(0x7019c, blade_flip_told);
		g.write(0x70080, blade_pointer_control);
		g.write(0x70084, POINTER_AT + blade_pointer_slot * POINTER_SLOT);
		IOSleep(20);                            // two pictures: the light comes on after them
	}
}

extern "C" void blade_screen_rest_ask(unsigned int level);
extern "C" void
blade_screen_rest_ask(unsigned int level)
{
	if (!blade_flip_told || !blade_bl_lock) {
		return;
	}
	blade_screen_rest_asked = level;
	IOLockLock(blade_bl_lock);
	blade_screen_planes = blade_planes;
	blade_planes_wanted = level >= 2;
	IOLockUnlock(blade_bl_lock);
	if (!level || level == 3) {
		blade_supply_back("asked for");
	} else if (!blade_supply_deeper()) {
		blade_screen_rest_asked = level == 2 ? 2 : 0;
	}
}

extern "C" void blade_screen_rest_look(uint64_t out[8]);
extern "C" void
blade_screen_rest_look(uint64_t out[8])
{
	out[0] = blade_screen_rest_asked;
	out[1] = blade_supply_deep ? blade_supply_got : 0;      // the deepest level allowed
	out[2] = blade_supply_dry;
	out[3] = blade_supply_seen;
	out[4] = blade_supply_failed;
	out[5] = blade_planes_dark;                             // times without reading the picture
	out[6] = blade_supply_got < SUPPLY_LEVELS ? blade_supply_times[blade_supply_got] : 0;
	out[7] = blade_planes_off;
}

// After blade_backlight_start(). Nothing on the chip changes before the screen first goes dark.
static void
blade_screen_rest_start(void)
{
	uint32_t wanted = 0;

	if (PE_parse_boot_argn("blade-screen-rest", &wanted, sizeof(wanted)) && wanted == 3 && blade_bl_lock) {
		// Not through blade_screen_rest_ask(): macOS has shown no picture yet, and it wants one. blade_planes() looks for one itself.
		IOLockLock(blade_bl_lock);
		blade_screen_rest_asked = 3;
		blade_planes_wanted = true;
		blade_screen_planes = blade_planes;
		IOLockUnlock(blade_bl_lock);
	}
}

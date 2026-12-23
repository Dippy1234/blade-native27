/*
 * Rest for the graphics part (RC6): until 23 December blade_gpu_start() woke it and never let go, so the whole processor package stayed up too.
 * Order and numbers as in Linux 6.12's i915 for this chip (gt/intel_rc6.c gen11_rc6_enable, intel_rc6_park and _unpark; intel_uncore.c for the
 * wake requests with their fallback). Off until debug.blade_gpu_rest (idle_sysctl.c) or the boot argument blade-gpu-rest sets it: 1 on, 2 on although the firmware's save area
 * is not seen. Everything that reads or writes 0x2000-0xefff or 0x1c0000 while it may rest must stand between blade_gpu_hold() and
 * blade_gpu_let_go(). Not needed for the screen (0x45000-0x7ffff), the page table and 0x101008. Tested by tests/gpu/rest_check.cpp.
 */
enum : uint32_t {
	REST_CONTROL = 0xa090, REST_STATE = 0xa094, REST_POWER_GATES = 0xa210, REST_COUNT = 0x138108, REST_NOW = 0x138060,
	REST_ALLOW = 1u << 18, REST_BY_ITSELF = 1u << 31 | 1u << 18 | 1u << 27, REST_GO = 4u << 16,
	WAKE_ASK = 1, WAKE_ASK_AGAIN = 1u << 15
};
static IOLock *blade_rest_lock;
static uint32_t blade_rest_holds = 1;           // the worker's own, from the start
static bool blade_rest_on;                      // the chip is set up for it
static bool blade_rest_broken;                  // it went wrong once: awake until the next start
static unsigned int blade_rest_asked;
static uint32_t blade_rest_signs[3];            // three settings as they must be after every wake
static uint64_t blade_rest_naps, blade_rest_losses, blade_rest_longest;

static bool
blade_rest_answer(uint32_t at, uint32_t bit, bool set, uint32_t microseconds)
{
	for (uint32_t i = 0; i <= microseconds; i++) {
		if (((blade_gpu_chip.read(at) & bit) != 0) == set) {
			return true;
		}
		IODelay(1);
	}
	return false;
}

static bool
blade_rest_wake_one(uint32_t request, uint32_t answer)
{
	blade_gpu &g = blade_gpu_chip;

	(void)blade_rest_answer(answer, WAKE_ASK, false, 2000);         // the last "let go" has arrived
	g.write(request, GPU_MASKED_ON(WAKE_ASK));
	if (blade_rest_answer(answer, WAKE_ASK, true, 2000)) {
		return true;
	}
	for (uint32_t pass = 1; pass <= 10; pass++) {                   // the chip can miss a request that meets one of its own
		g.write(request, GPU_MASKED_ON(WAKE_ASK_AGAIN));
		IODelay(10 * pass);
		(void)blade_rest_answer(answer, WAKE_ASK_AGAIN, true, 1000);
		const bool there = blade_gpu_chip.read(answer) & WAKE_ASK;
		g.write(request, GPU_MASKED_OFF(WAKE_ASK_AGAIN));
		if (there) {
			return true;
		}
	}
	return false;
}

static void
blade_rest_off(const char *why)                 // held
{
	blade_gpu &g = blade_gpu_chip;

	g.write(REST_POWER_GATES, 0);
	g.write(REST_CONTROL, 0);
	g.write(REST_STATE, 0);
	(void)g.read(REST_STATE);
	blade_rest_on = false;
	blade_rest_asked = 0;
	blade_say("blade-gpu-rest: off (%s), %llu naps, settings lost %llu times\n", why, blade_rest_naps, blade_rest_losses);
}

static void
blade_gpu_hold(void)
{
	blade_gpu &g = blade_gpu_chip;

	IOLockLock(blade_rest_lock);
	if (blade_rest_holds++ == 0) {
		const uint64_t start = gpu_now();
		bool good = blade_rest_wake_one(0xa278, 0xd84);
		good = blade_rest_wake_one(0xa188, 0x130044) && good;
		if (blade_gpu_video_reports) {
			good = blade_rest_wake_one(GPU_VIDEO_WAKE, GPU_VIDEO_AWAKE) && good;
		}
		const uint64_t took = gpu_now() - start;
		blade_rest_longest = took > blade_rest_longest ? took : blade_rest_longest;
		if (!good) {
			blade_rest_broken = true;
			blade_rest_off("it did not wake as asked");
		} else {
			g.write(REST_CONTROL, REST_BY_ITSELF);
			if (g.read(0x4008) != blade_rest_signs[0] || g.read(0xb024) != blade_rest_signs[1] || g.read(GPU_BASE + 0x80) != blade_rest_signs[2]) {
				if (++blade_rest_losses <= 3) {
					blade_say("blade-gpu-rest: settings lost: %#x %#x %#x, written again\n", g.read(0x4008), g.read(0xb024), g.read(GPU_BASE + 0x80));
				}
				blade_gpu_settings();
				if (blade_gpu_video_reports) {
					blade_gpu_video_settings();
				}
				if (blade_rest_losses >= 3) {
					blade_rest_broken = true;
					blade_rest_off("it forgets its settings");
				}
			}
		}
	}
	IOLockUnlock(blade_rest_lock);
}

static void
blade_gpu_let_go(void)
{
	blade_gpu &g = blade_gpu_chip;

	IOLockLock(blade_rest_lock);
	if (blade_rest_holds == 1 && !blade_rest_on) {
		// Rest went off between this hold and now: this hold stays, and with it the chip awake.
	} else if (--blade_rest_holds == 0) {
		g.write(REST_CONTROL, REST_ALLOW);
		g.write(REST_STATE, REST_GO);
		if (blade_gpu_video_reports) {
			g.write(GPU_VIDEO_BASE + 0x54, 10);     // it may have been started since
			g.write(GPU_VIDEO_WAKE, GPU_MASKED_OFF(WAKE_ASK));
		}
		g.write(0xa188, GPU_MASKED_OFF(WAKE_ASK));
		g.write(0xa278, GPU_MASKED_OFF(WAKE_ASK));
		blade_rest_naps++;
	}
	IOLockUnlock(blade_rest_lock);
}

// The worker, which holds: what was asked for, into the chip.
static void
blade_rest_follow(void)
{
	blade_gpu &g = blade_gpu_chip;

	IOLockLock(blade_rest_lock);
	const unsigned int asked = blade_rest_broken ? 0 : blade_rest_asked;
	blade_rest_asked = asked;
	if (!asked && blade_rest_on) {
		blade_rest_off("asked for");
	} else if (asked && !blade_rest_on) {
		const uint32_t place = g.read(0xd40), base = g.read(0xd48);
		blade_say("blade-gpu-rest: save area %#x %#x %#x, control %#x state %#x gates %#x, now %#x count %u\n", place, base, g.read(0x8504),
		    g.read(REST_CONTROL), g.read(REST_STATE), g.read(REST_POWER_GATES), g.read(REST_NOW), g.read(REST_COUNT));
		if (asked == 1 && (!(place & 1) || !(base & ~4095u))) {
			blade_rest_off("the firmware's save area is not seen; 2 tries it all the same");
		} else {
			blade_rest_signs[0] = g.read(0x4008);
			blade_rest_signs[1] = g.read(0xb024);
			blade_rest_signs[2] = g.read(GPU_BASE + 0x80);
			g.write(REST_CONTROL, 0);
			g.write(0xa09c, 54u << 16 | 85);
			g.write(0xa0a0, 150);
			g.write(0xa0a8, 125000);
			g.write(0xa0ac, 25);
			g.write(GPU_BASE + 0x54, 10);
			g.write(0xa0b0, 0);
			g.write(0xa0b8, 50000);
			g.write(REST_POWER_GATES, 0);           // parts of it alone: not used
			g.write(REST_CONTROL, REST_BY_ITSELF);
			blade_rest_on = true;
			blade_say("blade-gpu-rest: on\n");
		}
	}
	IOLockUnlock(blade_rest_lock);
}

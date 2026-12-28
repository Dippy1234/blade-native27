/*
 * The built-in screen really off, and on again: pipe, port, panel and their clock. For the trial in screen_deep.inc, with the backlight's lock held; its
 * planes and its light are off already. What the firmware chose (speed, lanes, strengths, times) is kept and used again, nothing is chosen anew.
 * Order, waits and bits: Linux 6.12, i915 display/intel_ddi.c (intel_ddi_post_disable_dp, tgl_ddi_pre_enable_dp, intel_ddi_prepare_link_retrain),
 * intel_pps.c, intel_dp_link_training.c, intel_dpll_mgr.c; the training as in our thunder/kext/light.inc.
 */
enum : uint32_t {
	OFF_CONF = 0x70008, OFF_FRAMES = 0x70040, OFF_FUNC = 0x60400, OFF_FUNC2 = 0x60404, OFF_TRAIN = 0x60540, OFF_PORT = 0x64000, OFF_CLOCK = 0x46140,
	OFF_GATES = 0x164280, OFF_PLL = 0x46010, OFF_PORT_WELL = 0x45454, OFF_AUX_WELL = 0x45444, OFF_PANEL_STATE = 0xc7200, OFF_PANEL = 0xc7204,
	OFF_TOP = 1u << 31, OFF_NEXT = 1u << 30, OFF_PORT_IDLE = 1u << 7, OFF_KEPT = 48
};
// Kept over the rest: times, sizes, link numbers, the clock's settings, the strengths of the four lanes. Whatever comes back different is written again.
static const uint32_t blade_off_places[] = {
	0x60000, 0x60004, 0x60008, 0x6000c, 0x60010, 0x60014, 0x6001c, 0x60028, 0x60030, 0x60034, 0x60040, 0x60044, 0x60410, 0x70030, 0x164284, 0x164288, 0x16428c, 0x164290,
	0x162014, 0x162028, 0x162888, 0x162890, 0x162894, 0x16289c, 0x162988, 0x162990, 0x162994, 0x16299c, 0x162a88, 0x162a90, 0x162a94, 0x162a9c,
	0x162b88, 0x162b90, 0x162b94, 0x162b9c };
enum : uint32_t { OFF_PLACES = sizeof(blade_off_places) / 4, OFF_PLACES_CLOCK = 18 };       // the first ones do not need the port's power
struct blade_off_state {
	bool off;
	uint32_t conf, func, func2, train, port, clock, gates, pll_at, pll, port_well, aux_well, panel, kept[OFF_KEPT];
	uint8_t speed[2], spread[2], more, rate, lanes[4], caps[16], light[4];           // the panel's 0x100, 0x107, 0x10a, 0x115, 0x103, 0, 0x720
};
static blade_off_state blade_off;
static uint32_t blade_off_said[8];              // step reached, tries, clock, lanes, status, status, places written again, ms it took

static void
blade_off_pause(uint32_t ms)
{
	if (!blade_screen_no_sleep) {
		IOSleep(ms);
		return;
	}
	for (uint32_t i = 0; i < ms * 10; i++) {
		IODelay(100);
	}
}

static bool
blade_off_wait(uint32_t at, uint32_t bits, uint32_t wanted, uint32_t ms)
{
	for (uint32_t i = 0; i < 100; i++) {            // the short ones first
		if ((blade_gpu_chip.read(at) & bits) == wanted) {
			return true;
		}
		IODelay(10);
	}
	for (uint32_t i = 0; i < ms; i++) {
		if ((blade_gpu_chip.read(at) & bits) == wanted) {
			return true;
		}
		blade_off_pause(1);
	}
	return (blade_gpu_chip.read(at) & bits) == wanted;
}

static void
blade_off_set(uint32_t at, uint32_t clear, uint32_t set)
{
	blade_gpu_chip.write(at, (blade_gpu_chip.read(at) & ~clear) | set);
	(void)blade_gpu_chip.read(at);
}

static bool
blade_off_tell(uint32_t at, uint8_t value)
{
	return blade_dpcd_write_locked(at, &value, 1);
}

// Only reads: is all as this file expects it?
static bool
blade_off_learn(void)
{
	blade_gpu &g = blade_gpu_chip;
	blade_off_state &s = blade_off;
	uint8_t status[3];

	s.conf = g.read(OFF_CONF);
	s.func = g.read(OFF_FUNC);
	s.func2 = g.read(OFF_FUNC2);
	s.train = g.read(OFF_TRAIN);
	s.port = g.read(OFF_PORT);
	s.clock = g.read(OFF_CLOCK);
	s.gates = g.read(OFF_GATES);
	s.pll_at = OFF_PLL + (s.gates & 3) * 4;
	s.pll = g.read(s.pll_at);
	s.port_well = g.read(OFF_PORT_WELL);
	s.aux_well = g.read(OFF_AUX_WELL);
	s.panel = g.read(OFF_PANEL);
	for (uint32_t i = 0; i < OFF_PLACES; i++) {
		s.kept[i] = g.read(blade_off_places[i]);
	}
	// pipe runs; one plain DP stream on port A with four lanes; its picture's own data; the port on, one of the first two clocks, locked; no scaler
	if (s.conf >> 30 != 3 || (s.func >> 24) != 0x8a || (s.func & 0xe) != 6 || !(s.train >> 31) || (s.train >> 8 & 7) != 3 || (s.train & 1u << 27) ||
	    (s.port & (OFF_TOP | OFF_PORT_IDLE | 0xe)) != (OFF_TOP | 6) || (s.gates & 3) > 1 || (s.gates & 1u << 10) || s.pll >> 30 != 3 ||
	    (g.read(0x68180) | g.read(0x68280)) >> 31 || !(s.panel & 1) || g.read(OFF_PANEL_STATE) >> 31 != 1 || !(s.port_well & 2) || !(s.aux_well & 2)) {
		return false;
	}
	return blade_dpcd_read_locked(0, s.caps, 16) && blade_dpcd_read_locked(0x100, s.speed, 2) && blade_dpcd_read_locked(0x107, s.spread, 2) &&
	    blade_dpcd_read_locked(0x10a, &s.more, 1) && blade_dpcd_read_locked(0x115, &s.rate, 1) && blade_dpcd_read_locked(0x103, s.lanes, 4) &&
	    blade_dpcd_read_locked(0x720, s.light, 4) && blade_dpcd_read_locked(0x202, status, 3) && (s.speed[1] & 0x1f) == 4 &&
	    status[0] == 0x77 && status[1] == 0x77 && (status[2] & 1);
}

static bool
blade_off_go(void)
{
	blade_off_state &s = blade_off;

	blade_off_said[0] = 1;
	if (s.off || !blade_off_learn()) {
		return false;
	}
	blade_off_said[0] = 2;
	blade_off_set(OFF_CONF, OFF_TOP, 0);
	if (!blade_off_wait(OFF_CONF, OFF_NEXT, 0, 100)) {
		blade_off_set(OFF_CONF, 0, OFF_TOP);    // it goes on running: nothing else was touched
		return false;
	}
	s.off = true;
	blade_gpu_chip.write(OFF_FUNC2, 0);
	blade_gpu_chip.write(OFF_FUNC, s.func & ~(OFF_TOP | 0xfu << 27 | 7u << 24));
	(void)blade_off_tell(0x600, 2);                 // the panel first, or it complains about the lost link
	blade_off_set(OFF_PORT, OFF_TOP, 0);
	blade_off_set(OFF_TRAIN, OFF_TOP, 0);
	(void)blade_off_wait(OFF_PORT, OFF_PORT_IDLE, OFF_PORT_IDLE, 2);
	blade_gpu_chip.write(OFF_CLOCK, 0);
	blade_off_set(OFF_PANEL, 0xf, 0);
	const bool dark = blade_off_wait(OFF_PANEL_STATE, OFF_TOP | 3u << 28, 0, 5000);
	blade_off_set(OFF_PORT_WELL, 2, 0);
	blade_off_set(OFF_AUX_WELL, 2, 0);
	(void)blade_off_wait(OFF_PORT_WELL, 1, 0, 2);
	blade_off_set(OFF_GATES, 0, 1u << 10);
	blade_off_set(s.pll_at, OFF_TOP, 0);
	(void)blade_off_wait(s.pll_at, OFF_NEXT, 0, 2);
	blade_off_set(s.pll_at, 1u << 27, 0);
	(void)blade_off_wait(s.pll_at, 1u << 26, 0, 2);
	blade_off_said[0] = 3;
	return dark;                                    // false: the caller switches it on again at once
}

static uint32_t
blade_off_again(uint32_t from, uint32_t to)
{
	uint32_t n = 0;
	for (uint32_t i = from; i < to; i++) {
		if (blade_gpu_chip.read(blade_off_places[i]) != blade_off.kept[i]) {
			blade_gpu_chip.write(blade_off_places[i], blade_off.kept[i]);
			n++;
		}
	}
	return n;
}

static bool
blade_off_train(void)
{
	blade_gpu &g = blade_gpu_chip;
	const blade_off_state &s = blade_off;
	const uint32_t base = (s.train & ~(7u << 8)) | OFF_TOP, rest = (s.caps[14] & 0x7f) > 4 ? 4 : s.caps[14] & 0x7f;
	const bool third = s.caps[2] >> 6 & 1;
	uint8_t status[3] = {}, table[16];
	bool awake = false, clock = false, all = false;

	for (uint32_t i = 0; i < 20 && !awake; i++) {   // just switched on, it may not answer yet
		awake = blade_off_tell(0x600, 1);
		if (!awake) {
			blade_off_pause(5);
		}
	}
	blade_off_said[0] = 6;
	if (!awake) {
		return false;
	}
	blade_off_pause(2);
	(void)blade_dpcd_read_locked(0x10, table, 16);  // WaEdpLinkRateDataReload
	if (!blade_off_tell(0x10a, s.more) || !blade_dpcd_write_locked(0x107, s.spread, 2) || !blade_off_tell(0x101, s.speed[1]) ||
	    !(s.speed[0] ? blade_off_tell(0x100, s.speed[0]) : blade_off_tell(0x115, s.rate))) {
		return false;
	}
	blade_off_said[0] = 7;
	g.write(OFF_TRAIN, base);                       // pattern 1, then the port
	(void)g.read(OFF_TRAIN);
	g.write(OFF_PORT, (s.port & ~OFF_PORT_IDLE) | OFF_TOP);
	if (!blade_off_wait(OFF_PORT, OFF_PORT_IDLE, 0, 3)) {
		return false;
	}
	blade_off_said[0] = 8;
	IODelay(600);
	if (!blade_dpcd_write_locked(0x103, s.lanes, 4) || !blade_off_tell(0x102, 0x21)) {
		return false;
	}
	for (uint32_t i = 0; i < 10 && !clock; i++) {
		IODelay(200);
		clock = blade_dpcd_read_locked(0x202, status, 3) && (status[0] & 0x11) == 0x11 && (status[1] & 0x11) == 0x11;
	}
	blade_off_said[2] = clock;
	if (clock) {
		g.write(OFF_TRAIN, base | (third ? 4u : 1u) << 8);
		(void)g.read(OFF_TRAIN);
		(void)blade_off_tell(0x102, third ? 0x23 : 0x22);
		for (uint32_t i = 0; i < 6 && !all; i++) {
			if (rest) {
				blade_off_pause(rest * 4);
			} else {
				IODelay(400);
			}
			all = blade_dpcd_read_locked(0x202, status, 3) && status[0] == 0x77 && status[1] == 0x77 && (status[2] & 1);
		}
	}
	blade_off_said[3] = all;
	blade_off_said[4] = (uint32_t)status[0] | (uint32_t)status[1] << 8 | (uint32_t)status[2] << 16;
	if (!blade_off_tell(0x102, 0) || !all) {
		return false;
	}
	g.write(OFF_TRAIN, base | 3u << 8);             // the picture's own data
	blade_off_said[0] = 9;
	return true;
}

static bool
blade_off_try_back(void)
{
	blade_gpu &g = blade_gpu_chip;
	const blade_off_state &s = blade_off;

	blade_off_said[0] = 4;
	blade_off_said[6] = blade_off_again(0, OFF_PLACES_CLOCK);
	blade_off_set(s.pll_at, 0, 1u << 27);
	if (!blade_off_wait(s.pll_at, 1u << 26, 1u << 26, 2)) {
		return false;
	}
	blade_off_set(s.pll_at, 0, OFF_TOP);
	if (!blade_off_wait(s.pll_at, OFF_NEXT, OFF_NEXT, 5)) {
		return false;
	}
	blade_off_said[0] = 5;
	if (!(g.read(OFF_PANEL_STATE) >> 31)) {         // it wants its half second of darkness first
		(void)blade_off_wait(OFF_PANEL_STATE, OFF_TOP | 7u << 27 | 0xf, 0, 3000);
	}
	g.write(OFF_PANEL, (s.panel & ~0xcu) | 3);
	if (!blade_off_wait(OFF_PANEL_STATE, OFF_TOP | 3u << 28 | 0xf, OFF_TOP | 8, 3000)) {
		return false;
	}
	g.write(OFF_GATES, (g.read(OFF_GATES) & ~3u) | (s.gates & 3));
	(void)g.read(OFF_GATES);
	blade_off_set(OFF_GATES, 1u << 10, 0);          // must be a write of its own
	blade_off_set(OFF_AUX_WELL, 0, 2);
	blade_off_set(OFF_PORT_WELL, 0, 2);
	if (!blade_off_wait(OFF_PORT_WELL, 1, 1, 2) || !blade_off_wait(OFF_AUX_WELL, 1, 1, 2)) {
		return false;
	}
	g.write(OFF_CLOCK, s.clock);
	g.write(OFF_FUNC2, 0);
	g.write(OFF_FUNC, s.func & ~OFF_TOP);
	blade_off_said[6] += blade_off_again(OFF_PLACES_CLOCK, OFF_PLACES);
	if (!blade_off_train()) {
		return false;
	}
	g.write(OFF_FUNC2, s.func2);
	g.write(OFF_FUNC, s.func);
	const uint32_t before = g.read(OFF_FRAMES);
	g.write(OFF_CONF, s.conf | OFF_TOP);
	if (!blade_off_wait(OFF_CONF, OFF_NEXT, OFF_NEXT, 50)) {
		return false;
	}
	blade_off_pause(60);
	if (g.read(OFF_FRAMES) == before) {
		return false;
	}
	blade_off_said[0] = 10;
	(void)blade_off_tell(0x721, s.light[1]);        // who sets its light, and how strong; the light itself is blade_screen_power()'s
	(void)blade_dpcd_write_locked(0x722, s.light + 2, 2);
	return true;
}

// True: it runs again.
static bool
blade_off_back(void)
{
	blade_off_state &s = blade_off;

	if (!s.off) {
		return true;
	}
	const uint64_t start = gpu_now();
	bool well = false;
	for (uint32_t i = 0; i < 3 && !well; i++) {
		blade_off_said[1] = i + 1;
		well = blade_off_try_back();
		if (!well) {                            // from the beginning, the panel's power too; after the last one a later key begins there
			blade_off_set(OFF_CONF, OFF_TOP, 0);
			(void)blade_off_wait(OFF_CONF, OFF_NEXT, 0, 100);
			blade_off_set(OFF_FUNC, OFF_TOP, 0);
			blade_off_set(OFF_PORT, OFF_TOP, 0);
			blade_off_set(OFF_TRAIN, OFF_TOP, 0);
			(void)blade_off_wait(OFF_PORT, OFF_PORT_IDLE, OFF_PORT_IDLE, 2);
			blade_off_set(OFF_PANEL, 0xf, 0);
			(void)blade_off_wait(OFF_PANEL_STATE, OFF_TOP | 3u << 28, 0, 3000);
		}
	}
	s.off = !well;
	blade_off_said[7] = (uint32_t)((gpu_now() - start) / 1000000);
	return well;
}

/*
 * Native Intel Tiger Lake (Gen12) eDP backlight driver for the built-in panel.
 * Supports both Intel South Display PWM (BXT/ICL/TGL 0xC8250/0xC8350) and eDP DPCD AUX brightness (0x700..0x723 via
 * DDI A AUX 0x64010..0x64024), auto-detecting whichever path UEFI left active and driving up to 100% hardware peak.
 *
 * Boot-args:
 *   blade-backlight=0      disable native backlight (falls back to AppleDisplay)
 *   blade-backlight=1      auto-detect active mode (default)
 *   blade-backlight=2      force eDP DPCD AUX mode
 *   blade-backlight=3      force South Display PWM1
 *   blade-backlight=4      force South Display PWM2
 *   blade-screen-off=0     the backlight stays on when macOS puts the screen to sleep
 *   blade-backlight-off=1  allow level 0 to turn backlight fully off (default 0 keeps a ~2% safe floor)
 */

struct blade_backlight_calls {
	void (*set)(uint32_t level);   // 0..1024
	uint32_t (*get)(void);         // 0..1024
};

enum blade_bl_kind : uint32_t {
	BL_NONE = 0,
	BL_PWM1 = 1,
	BL_PWM2 = 2,
	BL_DPCD = 3,
};

enum : uint32_t {
	BL_DDI_AUX_CTL_A  = 0x64010u,
	BL_DDI_AUX_DATA_A = 0x64014u,
	BL_PP_CONTROL     = 0xC7204u,
	BL_PWM_CTL1       = 0xC8250u,
	BL_PWM_FREQ1      = 0xC8254u,
	BL_PWM_DUTY1      = 0xC8258u,
	BL_PWM_CTL2       = 0xC8350u,
	BL_PWM_FREQ2      = 0xC8354u,
	BL_PWM_DUTY2      = 0xC8358u,

	BL_AUX_SEND_BUSY  = 1u << 31,
	BL_AUX_DONE       = 1u << 30,
	BL_AUX_TIMEOUT    = 1u << 28,
	BL_AUX_TIMEOUT_MX = 3u << 26,
	BL_AUX_RX_ERR     = 1u << 25,
	BL_AUX_MSG_SHIFT  = 20,
};

static IOLock *blade_bl_lock;
static blade_bl_kind blade_bl_mode = BL_NONE;
static uint32_t blade_bl_max_hw;
static uint32_t blade_bl_level = 768;
static bool blade_bl_invert;
static bool blade_bl_dpcd16;
static bool blade_bl_product;
static bool blade_bl_allow_off;
static uint32_t blade_bl_logged;
static bool blade_bl_dark, blade_bl_panel_lit;         // off because macOS put the screen to sleep; the panel's own switch was on before
static uint32_t blade_bl_slept;
static bool blade_screen_no_sleep;                      // flip.inc: a crash or the end, nobody may sleep
static void (*blade_screen_deep_stop)(void);           // screen_deep.inc, once asked for: ends its trial
static void (*blade_screen_planes)(bool on);            // screen_rest.inc, once asked for

static bool
blade_dp_aux_xfer_locked(const uint8_t *tx, uint32_t tx_len, uint8_t *rx, uint32_t *rx_len_out)
{
	blade_gpu &g = blade_gpu_chip;
	if (!g.regs || tx_len < 4 || tx_len > 20) {
		return false;
	}
	uint32_t ctl = g.read(BL_DDI_AUX_CTL_A);
	if (ctl == 0xffffffffu) {
		return false;
	}
	for (uint32_t w = 0; w < 50 && (ctl & BL_AUX_SEND_BUSY); w++) {
		IODelay(100);
		ctl = g.read(BL_DDI_AUX_CTL_A);
	}
	if (ctl & BL_AUX_SEND_BUSY) {
		return false;
	}
	uint32_t low = ctl & 0x000fffffu;
	if ((low & 0x1fu) == 0) {
		low = (17u << 5) | 17u; // SKL/ICL/TGL standard 18 FW sync + 18 sync pulses
	}
	for (uint32_t i = 0; i < 5; i++) {
		uint32_t word = 0;
		for (uint32_t b = 0; b < 4; b++) {
			const uint32_t idx = i * 4 + b;
			if (idx < tx_len) {
				word |= (uint32_t)tx[idx] << (24 - b * 8);
			}
		}
		g.write(BL_DDI_AUX_DATA_A + i * 4, word);
	}
	const uint32_t send = BL_AUX_SEND_BUSY | BL_AUX_DONE | BL_AUX_TIMEOUT | BL_AUX_TIMEOUT_MX | BL_AUX_RX_ERR |
	    ((tx_len & 0x1fu) << BL_AUX_MSG_SHIFT) | low;
	g.write(BL_DDI_AUX_CTL_A, send);

	uint32_t st = send;
	for (uint32_t w = 0; w < 200; w++) {
		IODelay(50);
		st = g.read(BL_DDI_AUX_CTL_A);
		if (!(st & BL_AUX_SEND_BUSY)) {
			break;
		}
	}
	// Clear sticky status flags (bit 31 = 0 so no new send is triggered).
	g.write(BL_DDI_AUX_CTL_A, (st & ~BL_AUX_SEND_BUSY) | BL_AUX_DONE | BL_AUX_TIMEOUT | BL_AUX_RX_ERR);

	if ((st & (BL_AUX_SEND_BUSY | BL_AUX_TIMEOUT | BL_AUX_RX_ERR)) || !(st & BL_AUX_DONE)) {
		return false;
	}
	uint32_t got = (st >> BL_AUX_MSG_SHIFT) & 0x1fu;
	if (got == 0 || got > 20) {
		return false;
	}
	for (uint32_t i = 0; i < 5 && i * 4 < got; i++) {
		const uint32_t word = g.read(BL_DDI_AUX_DATA_A + i * 4);
		for (uint32_t b = 0; b < 4 && i * 4 + b < got; b++) {
			rx[i * 4 + b] = (uint8_t)((word >> (24 - b * 8)) & 0xffu);
		}
	}
	*rx_len_out = got;
	return true;
}

static bool
blade_dpcd_read_locked(uint32_t addr, uint8_t *out, uint32_t len)
{
	if (len == 0 || len > 16) {
		return false;
	}
	uint8_t tx[4] = {
		(uint8_t)((0x9u << 4) | ((addr >> 16) & 0xfu)),
		(uint8_t)((addr >> 8) & 0xffu),
		(uint8_t)(addr & 0xffu),
		(uint8_t)(len - 1),
	};
	for (uint32_t attempt = 0; attempt < 8; attempt++) {
		uint8_t rx[20] = {};
		uint32_t got = 0;
		if (!blade_dp_aux_xfer_locked(tx, 4, rx, &got)) {
			IODelay(500);
			continue;
		}
		const uint8_t reply = (rx[0] >> 4) & 0x3u;
		if (reply == 0x0u && got >= 1 + len) {
			memcpy(out, rx + 1, len);
			return true;
		}
		if (reply == 0x2u) { // AUX_DEFER
			IODelay(500);
			continue;
		}
		return false;
	}
	return false;
}

static bool
blade_dpcd_write_locked(uint32_t addr, const uint8_t *in, uint32_t len)
{
	if (len == 0 || len > 4) {
		return false;
	}
	uint8_t tx[8] = {
		(uint8_t)((0x8u << 4) | ((addr >> 16) & 0xfu)),
		(uint8_t)((addr >> 8) & 0xffu),
		(uint8_t)(addr & 0xffu),
		(uint8_t)(len - 1),
	};
	memcpy(tx + 4, in, len);
	for (uint32_t attempt = 0; attempt < 8; attempt++) {
		uint8_t rx[20] = {};
		uint32_t got = 0;
		if (!blade_dp_aux_xfer_locked(tx, 4 + len, rx, &got)) {
			IODelay(500);
			continue;
		}
		const uint8_t reply = (rx[0] >> 4) & 0x3u;
		if (reply == 0x0u) {
			return true;
		}
		if (reply == 0x2u) { // AUX_DEFER
			IODelay(500);
			continue;
		}
		return false;
	}
	return false;
}

static uint32_t
blade_backlight_get(void)
{
	return blade_bl_level;
}

static void
blade_backlight_set(uint32_t level)
{
	if (!blade_bl_lock || blade_bl_mode == BL_NONE || !blade_bl_max_hw || !blade_gpu_chip.regs) {
		return;
	}
	if (level > 1024u) {
		level = 1024u;
	}
	IOLockLock(blade_bl_lock);
	blade_bl_level = level;
	if (blade_bl_dark) {                    // asleep: only remembered, for when it wakes
		IOLockUnlock(blade_bl_lock);
		return;
	}

	const uint32_t min_hw = blade_bl_allow_off ? 0u : (blade_bl_max_hw / 50u ? blade_bl_max_hw / 50u : 1u);
	uint32_t raw = 0;
	if (level == 0u) {
		raw = min_hw;
	} else if (level >= 1024u) {
		raw = blade_bl_max_hw;
	} else {
		raw = min_hw + (uint32_t)(((uint64_t)(blade_bl_max_hw - min_hw) * level + 512u) / 1024u);
	}

	bool ok = true;
	if (blade_bl_mode == BL_PWM1 || blade_bl_mode == BL_PWM2) {
		// If eDP panel is in product mode (PWM * DPCD), unlock DPCD to 100% so PWM reaches full hardware peak.
		if (blade_bl_product) {
			uint8_t full[2] = { 0xffu, 0xffu };
			blade_dpcd_write_locked(0x722u, full, blade_bl_dpcd16 ? 2u : 1u);
			blade_bl_product = false;
		}
		const uint32_t duty = blade_bl_invert ? (blade_bl_max_hw - raw) : raw;
		const uint32_t reg = blade_bl_mode == BL_PWM1 ? BL_PWM_DUTY1 : BL_PWM_DUTY2;
		blade_gpu_chip.write(reg, duty);
	} else if (blade_bl_mode == BL_DPCD) {
		if (blade_bl_dpcd16) {
			uint8_t buf[2] = { (uint8_t)((raw >> 8) & 0xffu), (uint8_t)(raw & 0xffu) };
			ok = blade_dpcd_write_locked(0x722u, buf, 2u);
		} else {
			uint8_t b = (uint8_t)(raw & 0xffu);
			ok = blade_dpcd_write_locked(0x722u, &b, 1u);
		}
	}
	if (blade_bl_logged < 6) {
		blade_bl_logged++;
		blade_say("blade-backlight: set level=%u -> raw=%u/%u (mode=%u, ok=%d)\n", level, raw, blade_bl_max_hw,
		    (uint32_t)blade_bl_mode, ok ? 1 : 0);
	}
	IOLockUnlock(blade_bl_lock);
}

// macOS's display wrangler put the screen to sleep or woke it (IOPMrootDomain::displayWranglerNotification). The picture stays; the light goes.
// Order as Linux' intel_pps_backlight_off and intel_backlight_disable: the panel's switch (PP_CONTROL bit 2), then the strength; back in reverse.
extern "C" void blade_screen_power(bool on);
extern "C" void blade_rest_lit(void);           // idle_sysctl.c
extern "C" void blade_apps_lit(void);           // darwin27/dark_apps.inc
extern "C" unsigned int blade_screen_is_dark(void);
extern "C" unsigned int
blade_screen_is_dark(void)
{
	return __atomic_load_n(&blade_bl_dark, __ATOMIC_ACQUIRE);
}
extern "C" void
blade_screen_power(bool on)
{
	enum : uint32_t { LIGHT = 1u << 2 };
	uint32_t wanted = 1;

	PE_parse_boot_argn("blade-screen-off", &wanted, sizeof(wanted));
	if (!blade_bl_lock || blade_bl_mode == BL_NONE || !blade_bl_max_hw || !blade_gpu_chip.regs || (!on && !wanted)) {
		return;
	}
	IOLockLock(blade_bl_lock);
	if (blade_bl_dark == !on) {
		IOLockUnlock(blade_bl_lock);
		return;
	}
	const uint32_t panel = blade_gpu_chip.read(BL_PP_CONTROL);
	const uint32_t duty = blade_bl_mode == BL_PWM1 ? BL_PWM_DUTY1 : BL_PWM_DUTY2;
	uint8_t enable = 0;
	if (!on) {
		blade_bl_panel_lit = panel != 0xffffffffu && (panel & LIGHT);
		if (blade_bl_panel_lit) {
			blade_gpu_chip.write(BL_PP_CONTROL, panel & ~LIGHT);
		}
		if (blade_bl_mode != BL_DPCD) {
			blade_gpu_chip.write(duty, blade_bl_invert ? blade_bl_max_hw : 0u);
		} else if (blade_dpcd_read_locked(0x720u, &enable, 1u)) {
			enable &= (uint8_t)~1u;
			blade_dpcd_write_locked(0x720u, &enable, 1u);
		}
		blade_bl_dark = true;
		blade_bl_slept++;
		if (blade_screen_planes) {
			blade_screen_planes(false);
		}
		IOLockUnlock(blade_bl_lock);
	} else {
		if (blade_screen_deep_stop) {
			blade_screen_deep_stop();       // first of all: the way to the panel needs the chip awake
		}
		if (blade_bl_mode == BL_DPCD && blade_dpcd_read_locked(0x720u, &enable, 1u)) {
			enable |= 1u;
			blade_dpcd_write_locked(0x720u, &enable, 1u);
		}
		if (blade_screen_planes) {
			blade_screen_planes(true);      // the picture first, then the light
		}
		__atomic_store_n(&blade_bl_dark, false, __ATOMIC_RELEASE);
		const uint32_t level = blade_bl_level;
		IOLockUnlock(blade_bl_lock);
		blade_rest_lit();
		blade_apps_lit();
		blade_backlight_set(level);
		if (blade_bl_panel_lit) {
			blade_gpu_chip.write(BL_PP_CONTROL, blade_gpu_chip.read(BL_PP_CONTROL) | LIGHT);
		}
	}
	if (blade_bl_slept <= 20 || !(blade_bl_slept & (blade_bl_slept - 1))) {
		blade_say("blade-backlight: screen %s, %u (panel %#x)\n", on ? "awake" : "asleep", blade_bl_slept, panel);
	}
}

// Called after blade_gpu_start(), before XnuAppleIntelFramebuffer starts.
static bool
blade_backlight_start(blade_backlight_calls *calls)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t wanted = 1;
	uint32_t allow_off = 0;

	PE_parse_boot_argn("blade-backlight", &wanted, sizeof(wanted));
	PE_parse_boot_argn("blade-backlight-off", &allow_off, sizeof(allow_off));
	blade_bl_allow_off = (allow_off != 0);
	if (!wanted || !g.regs) {
		return false;
	}
	if (!blade_bl_lock) {
		blade_bl_lock = IOLockAlloc();
		if (!blade_bl_lock) {
			return false;
		}
	}

	const uint32_t ctl1 = g.read(BL_PWM_CTL1), freq1 = g.read(BL_PWM_FREQ1), duty1 = g.read(BL_PWM_DUTY1);
	const uint32_t ctl2 = g.read(BL_PWM_CTL2), freq2 = g.read(BL_PWM_FREQ2), duty2 = g.read(BL_PWM_DUTY2);
	const uint32_t pp = g.read(BL_PP_CONTROL);
	const uint32_t aux_ctl = g.read(BL_DDI_AUX_CTL_A);
	blade_say("blade-backlight: pwm1 ctl=%#x freq=%u duty=%u, pwm2 ctl=%#x freq=%u duty=%u, pp=%#x, aux=%#x\n",
	    ctl1, freq1, duty1, ctl2, freq2, duty2, pp, aux_ctl);

	uint8_t d700[5] = {}, d720[5] = {}, d340[5] = {};
	IOLockLock(blade_bl_lock);
	const bool ok700 = blade_dpcd_read_locked(0x700u, d700, 5);
	const bool ok720 = ok700 && blade_dpcd_read_locked(0x720u, d720, 5);
	const bool ok340 = ok700 && blade_dpcd_read_locked(0x340u, d340, 5);
	IOLockUnlock(blade_bl_lock);

	blade_say("blade-backlight: dpcd 700(%d)=%02x %02x %02x %02x %02x, 720(%d)=%02x %02x %02x %02x %02x, 340(%d)=%02x %02x %02x %02x %02x\n",
	    ok700 ? 1 : 0, d700[0], d700[1], d700[2], d700[3], d700[4],
	    ok720 ? 1 : 0, d720[0], d720[1], d720[2], d720[3], d720[4],
	    ok340 ? 1 : 0, d340[0], d340[1], d340[2], d340[3], d340[4]);

	const bool pwm1_on = ((ctl1 >> 31) & 1u) && freq1 > 0;
	const bool pwm2_on = ((ctl2 >> 31) & 1u) && freq2 > 0;
	const bool dpcd_cap = ok700 && ok720 && ((d700[1] & 0x04u) != 0) && ((d700[2] & 0x02u) != 0);
	const uint8_t dpcd_ctrl_mode = ok720 ? (d720[1] & 0x03u) : 0u;
	blade_bl_dpcd16 = dpcd_cap && ((d700[2] & 0x04u) != 0);

	blade_bl_mode = BL_NONE;
	if (wanted == 2 && dpcd_cap) {
		blade_bl_mode = BL_DPCD;
	} else if (wanted == 3 && pwm1_on) {
		blade_bl_mode = BL_PWM1;
	} else if (wanted == 4 && pwm2_on) {
		blade_bl_mode = BL_PWM2;
	} else if (wanted == 1) {
		if (dpcd_cap && (dpcd_ctrl_mode == 2u || (!pwm1_on && !pwm2_on))) {
			blade_bl_mode = BL_DPCD;
		} else if (pwm1_on) {
			blade_bl_mode = BL_PWM1;
		} else if (pwm2_on) {
			blade_bl_mode = BL_PWM2;
		}
	}

	if (blade_bl_mode == BL_NONE) {
		blade_say("blade-backlight: no supported active backlight controller found\n");
		return false;
	}

	if (blade_bl_mode == BL_PWM1 || blade_bl_mode == BL_PWM2) {
		const uint32_t ctl = blade_bl_mode == BL_PWM1 ? ctl1 : ctl2;
		const uint32_t freq = blade_bl_mode == BL_PWM1 ? freq1 : freq2;
		const uint32_t duty = blade_bl_mode == BL_PWM1 ? duty1 : duty2;
		blade_bl_max_hw = freq;
		blade_bl_invert = ((ctl >> 29) & 1u) != 0;
		blade_bl_product = dpcd_cap && (dpcd_ctrl_mode == 3u);
		const uint32_t clamped = duty > freq ? freq : duty;
		const uint32_t raw = blade_bl_invert ? (freq - clamped) : clamped;
		uint64_t lvl = ((uint64_t)raw * 1024u + freq / 2u) / freq;
		if (blade_bl_product) {
			const uint32_t dmax = blade_bl_dpcd16 ? 0xffffu : 0xffu;
			const uint32_t dcur = blade_bl_dpcd16 ? (((uint32_t)d720[2] << 8) | d720[3]) : d720[2];
			lvl = (lvl * dcur + dmax / 2u) / dmax;
		}
		blade_bl_level = lvl > 1024u ? 1024u : (uint32_t)lvl;
		blade_say("blade-backlight: ready, mode=PWM%u freq=%u duty=%u invert=%d product=%d init=%u/1024\n",
		    blade_bl_mode == BL_PWM1 ? 1u : 2u, freq, duty, blade_bl_invert ? 1 : 0, blade_bl_product ? 1 : 0,
		    blade_bl_level);
	} else {
		blade_bl_max_hw = blade_bl_dpcd16 ? 0xffffu : 0xffu;
		blade_bl_invert = false;
		blade_bl_product = false;
		// Ensure DPCD backlight mode & enable bit are set if we forced or auto-selected DPCD with PWM off.
		if (dpcd_ctrl_mode != 2u || !(d720[0] & 0x01u)) {
			uint8_t en = (uint8_t)(d720[0] | 0x01u);
			uint8_t md = (uint8_t)((d720[1] & ~0x03u) | 0x02u);
			IOLockLock(blade_bl_lock);
			blade_dpcd_write_locked(0x721u, &md, 1u);
			blade_dpcd_write_locked(0x720u, &en, 1u);
			IOLockUnlock(blade_bl_lock);
		}
		const uint32_t cur = blade_bl_dpcd16 ? (((uint32_t)d720[2] << 8) | d720[3]) : d720[2];
		uint64_t lvl = ((uint64_t)cur * 1024u + blade_bl_max_hw / 2u) / blade_bl_max_hw;
		blade_bl_level = lvl > 1024u ? 1024u : (uint32_t)lvl;
		blade_say("blade-backlight: ready, mode=DPCD-%ubit cur=%u/%u init=%u/1024\n",
		    blade_bl_dpcd16 ? 16u : 8u, cur, blade_bl_max_hw, blade_bl_level);
	}

	calls->set = blade_backlight_set;
	calls->get = blade_backlight_get;
	return true;
}

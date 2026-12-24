// Which outside monitors the graphics chip can reach, and their names: asked over DisplayPort's side channel, no picture. Everything that is
// switched on for it is switched off again. Registers and order as in Linux's i915 (v6.12): intel_tc.c, intel_dp_aux.c (MIT) and
// intel_display_power_well.c (tgl_tc_cold_request, icl_tc_phy_aux_power_well_enable), for Tiger Lake's USB-C ports.
struct MonitorChip {
	volatile uint32_t *regs;
	uint32_t read(uint32_t at) const { return regs[at / 4]; }
	void write(uint32_t at, uint32_t value) const { regs[at / 4] = value; }
};

enum : uint32_t {
	HOT_STATE = 0x44470, HOT_TBT = 0x44030, HOT_TC = 0x44038, WELLS = 0x45404, WELLS_AUX = 0x45444, MAILBOX = 0x138124, MAIL_LOW = 0x138128,
	MAIL_HIGH = 0x13812c, AUX_BUSY = 1u << 31, AUX_DONE = 1u << 30, AUX_LATE = 1u << 28, AUX_BAD = 1u << 25, AUX_THUNDER = 1u << 11, MONITOR_PORTS = 4,
};

// The USB-C part must not fall into its deepest sleep meanwhile.
static bool
monitorAwake(const MonitorChip &g, bool hold)
{
	for (int go = 0; go < 3; go++) {
		if (!(g.read(MAILBOX) >> 31)) {
			g.write(MAIL_LOW, hold ? 0 : 1);
			g.write(MAIL_HIGH, 0);
			g.write(MAILBOX, 1u << 31 | 0x26);
			for (int i = 0; i < 100; i++) {
				IODelay(10);
				const uint32_t now = g.read(MAILBOX);
				if (!(now >> 31)) {
					if ((now & 0xff) == 0 && !(hold && (g.read(MAIL_LOW) & 1))) {
						return true;
					}
					break;
				}
			}
		}
		IOSleep(1);
	}
	return false;
}

// Up to 16 bytes. Returns how many came, or -1.
static int
monitorSend(const MonitorChip &g, uint32_t port, const uint32_t *words, uint32_t length, uint32_t bytes, uint8_t *out, uint32_t *last)
{
	const uint32_t control = 0x64310 + port * 0x100, store = control + 4;

	for (int go = 0; go < 8; go++) {
		if (g.read(control) & AUX_BUSY) {
			IOSleep(5);
			continue;
		}
		for (uint32_t i = 0; i * 4 < length; i++) {
			g.write(store + i * 4, words[i]);
		}
		// the longest wait, and the sync lengths of skl_get_aux_send_ctl()
		g.write(control, AUX_BUSY | AUX_DONE | 1u << 29 | AUX_LATE | 3u << 26 | AUX_BAD | length << 20 | AUX_THUNDER | (18 - 1) << 5 | (32 - 1));
		uint32_t now = AUX_BUSY;
		for (int i = 0; i < 20 && (now & AUX_BUSY); i++) {
			IOSleep(1);
			now = g.read(control);
		}
		*last = now;
		g.write(control, (now & ~AUX_BUSY) | AUX_DONE | AUX_LATE | AUX_BAD);
		if ((now & AUX_BUSY) || (now & (AUX_LATE | AUX_BAD)) || !(now & AUX_DONE)) {
			IOSleep(1);
			continue;
		}
		const uint32_t came = now >> 20 & 31;
		uint32_t answer[5];
		for (uint32_t i = 0; i < 5; i++) {
			answer[i] = g.read(store + i * 4);
		}
		if (came == 0 || came > 17) {
			continue;
		}
		if (auxByte(answer, 0) >> 4) {                  // "not now" or "no"
			IOSleep(1);
			continue;
		}
		uint32_t n = came - 1;
		n = n > bytes ? bytes : n;
		for (uint32_t i = 0; out && i < n; i++) {
			out[i] = auxByte(answer, i + 1);
		}
		return (int)n;
	}
	return -1;
}

static int
monitorAsk(const MonitorChip &g, uint32_t port, uint32_t what, uint32_t address, uint32_t bytes, uint8_t *out, uint8_t data, uint32_t *last)
{
	uint32_t words[2];
	const uint32_t length = auxMessage(words, what, address, bytes, data);
	return monitorSend(g, port, words, length, bytes, out, last);
}

// 0: the monitor took it.
static int
monitorTell(const MonitorChip &g, uint32_t port, uint32_t address, uint32_t bytes, const uint8_t *data)
{
	uint32_t words[5], last = 0;
	const uint32_t length = auxTell(words, address, bytes, data);
	return monitorSend(g, port, words, length, 0, nullptr, &last);
}

// The monitor's 128 bytes about itself (EDID). Returns how many came.
static int
monitorDescription(const MonitorChip &g, uint32_t port, uint8_t edid[128])
{
	uint32_t last = 0;
	int have = 0;
	if (monitorAsk(g, port, AUX_WRITE_MORE, 0x50, 1, nullptr, 0, &last) >= 0) {
		while (have < 128) {
			const uint32_t ask = 128 - have < 16 ? 128 - have : 16;
			const int n = monitorAsk(g, port, have + ask == 128 ? AUX_READ : AUX_READ_MORE, 0x50, ask, edid + have, 0, &last);
			if (n <= 0) {
				break;
			}
			have += n;
		}
	}
	return have;
}

static void
monitorPort(const MonitorChip &g, uint32_t port, IOService *say)
{
	const uint32_t control = 0x64310 + port * 0x100, well = (9 + port) * 2, before = g.read(control);
	const bool on = g.read(WELLS_AUX) >> (well + 1) & 1;
	uint32_t last = 0;
	uint8_t caps[16] = {}, edid[128] = {};

	if (before & AUX_BUSY) {
		blade_say("blade-monitors: port %u is in use\n", port);
		return;
	}
	g.write(control, before | AUX_THUNDER);
	g.write(WELLS_AUX, g.read(WELLS_AUX) | 2u << well);
	int waited = 0;
	for (; waited < 20 && !(g.read(WELLS_AUX) >> well & 1); waited++) {
		IOSleep(1);
	}
	blade_say("blade-monitors: port %u power %#x after %d ms\n", port, g.read(WELLS_AUX), waited);
	if (g.read(WELLS_AUX) >> well & 1) {
		const int got = monitorAsk(g, port, AUX_NATIVE_READ, 0, 16, caps, 0, &last);
		uint8_t many = 0;
		blade_say("blade-monitors: port %u DisplayPort %#x speed %#x lanes %#x (%d bytes, last %#x)\n", port, caps[0], caps[1], caps[2], got, last);
		if (got > 0) {
			monitorAsk(g, port, AUX_NATIVE_READ, 0x21, 1, &many, 0, &last);
			const int have = monitorDescription(g, port, edid);
			const MonitorWords m = monitorRead(edid);
			blade_say("blade-monitors: port %u several on one line %u; %d bytes, right %d: \"%s\" %ux%u at %u\n", port, many & 1, have, m.right,
			    m.name, m.width, m.height, m.hertz);
			if (have == 128 && m.right && say != nullptr) {
				static const char *const keys[MONITOR_PORTS] = {"Monitor0", "Monitor1", "Monitor2", "Monitor3"};
				say->setProperty(keys[port], m.name[0] ? m.name : "no name");
			}
		}
	}
	if (!on) {
		g.write(WELLS_AUX, g.read(WELLS_AUX) & ~(2u << well));
		IOSleep(2);
	}
	g.write(control, (g.read(control) & ~(AUX_BUSY | AUX_THUNDER | AUX_DONE | AUX_LATE | AUX_BAD)) | (before & AUX_THUNDER));
}

static IOReturn
monitorsLook(IOService *say)
{
	OSDictionary *match = IOService::serviceMatching("IOPCIDevice");
	OSString *number = OSString::withCString("0x9a498086");
	match->setObject("IOPCIMatch", number);
	number->release();
	OSIterator *found = IOService::getMatchingServices(match);
	match->release();
	IOService *pci = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr;
	IOMemoryMap *map = pci ? pci->mapDeviceMemoryWithIndex(0, kIOMapInhibitCache) : nullptr;
	IOReturn result = kIOReturnNotFound;

	if (map != nullptr && map->getLength() == 16u << 20) {
		const MonitorChip g = {(volatile uint32_t *)map->getVirtualAddress()};
		const uint32_t tbt = g.read(HOT_TBT), tc = g.read(HOT_TC);
		blade_say("blade-monitors: state %#x mask %#x ctl %#x %#x wells %#x aux %#x\n", g.read(HOT_STATE), g.read(0x44474), tbt, tc, g.read(WELLS),
		    g.read(WELLS_AUX));
		const uint32_t mask = g.read(0x44474);
		g.write(0x44474, ~0u);                   // the state is read by hand, no interrupt
		const bool held = monitorAwake(g, true);
		g.write(HOT_TBT, tbt | 0x8888);
		g.write(HOT_TC, tc | 0x8888);
		IOSleep(200);
		const uint32_t state = g.read(HOT_STATE);
		blade_say("blade-monitors: awake %d state %#x; sockets %#x %#x %#x lanes %#x; second %#x %#x %#x lanes %#x\n", held, state, g.read(0x1638a0),
		    g.read(0x163890), g.read(0x163894), g.read(0x1638c0), g.read(0x16e8a0), g.read(0x16e890), g.read(0x16e894), g.read(0x16e8c0));
		for (uint32_t i = 0; i < MONITOR_PORTS; i++) {
			blade_say("blade-monitors: port %u thunderbolt %u usb-c %u buffer %#x\n", i, state >> i & 1, state >> (16 + i) & 1, g.read(0x64300 + i * 0x100));
			if (held && (state >> i & 1)) {
				monitorPort(g, i, say);
			}
		}
		g.write(HOT_TBT, tbt);
		g.write(HOT_TC, tc);
		g.write(0x44478, 0x003f003f);            // what was noted meanwhile
		g.write(0x44474, mask);
		if (held) {
			monitorAwake(g, false);
		}
		blade_say("blade-monitors: look finished, wells aux %#x\n", g.read(WELLS_AUX));
		result = kIOReturnSuccess;
	}
	OSSafeReleaseNULL(map);
	OSSafeReleaseNULL(found);
	return result;
}

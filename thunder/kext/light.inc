// Lights up to two outside monitors behind a Thunderbolt dock (one with a still test picture), and puts everything back again. By hand only
// (tools/thunderbolt.sh plan|light|screen). Order and registers as in Linux's i915 v6.12 (MIT): hsw_crtc_enable(), tgl_ddi_pre_enable_dp(),
// intel_enable_ddi(), intel_dp_link_training.c, icl_calc_tbt_pll(), skl_watermark.c.
// The built-in screen keeps pipe A and the first half of the picture buffer. The first monitor has pipe and transcoder C, the second D (all of
// D's registers 0x1000 further, but for those written out), each a quarter of the buffer: Linux gives C and D the second half too
// (tgl_allowed_dbufs). They share the Thunderbolt clock; picture addresses are above those of rootprobe/flip.inc.
enum : uint32_t {
	LIGHT_AT = 0x74000000, LIGHT_ROOM = 0x2000000, LIGHT_AHEAD = 168, LIGHT_PICTURES = 3, LIGHTS = 2, LIGHT_BLOCKS = 512,
	C_HTOTAL = 0x62000, C_SIZE = 0x6201c, C_DATA_M = 0x62030, C_FUNC = 0x62400, C_MSA = 0x62410, C_TRAIN = 0x62540, C_TRAINED = 0x62544,
	C_CONF = 0x72008, C_MISC = 0x72030, C_CHICKEN = 0x72038, C_CREDIT = 0x7203c, C_FRAMES = 0x72040, C_STATUS = 0x72058, C_PLANE = 0x72180,
	C_CLOCK = 0x46148, C_LINE_TIME = 0x45278, C_DELAY = 0x420c8, CLOCK_GATES = 0x164280, TBT_CLOCK = 0x46020, TBT_CLOCK0 = 0x16429c,
	TBT_CLOCK1 = 0x1642a0, SLICE_1 = 0x45008, SLICE_2 = 0x44fe8, FUSES = 0x42000, PARTS_MISSING = 0x51000, BIT31 = 1u << 31, BIT30 = 1u << 30,
};

struct LightState {
	IOService *pci;
	IOMemoryMap *map;
	IOBufferMemoryDescriptor *picture[LIGHT_PICTURES];
	uint64_t *entries;                      // what stood in the picture table before
	uint32_t pictures;                      // 1: the test picture; 3: a screen for macOS
	uint32_t number;                        // 0: pipe C, 1: pipe D
	uint32_t pages, port, aux;
	bool asked, well, deep, gate, lit, planned, stuck, gone;
};
static LightState light_state[LIGHTS];
// What both monitors need: made ready by the first, put back by the last.
struct LightShared {
	uint32_t dock_tbt, dock_tc, mask;
	bool ready, held, clock, slice;
};
static LightShared light_shared;
static void outsideClose(uint32_t number);         // outside.inc: nobody draws into the pictures from here on
static void outsideDrop(uint32_t number);          // outside.inc: the pipe has stopped, macOS's pictures are let go
static void outsideOpen(uint32_t number, const LightTiming &t, uint32_t row, const uint8_t edid[128]);

static bool
lightWait(const MonitorChip &g, uint32_t at, uint32_t bits, uint32_t wanted, uint32_t microseconds)
{
	for (uint32_t i = 0; i <= microseconds; i += 10) {
		if ((g.read(at) & bits) == wanted) {
			return true;
		}
		IODelay(10);
	}
	return false;
}

// The other monitor's, null when it is dark.
static LightState *
lightOther(const LightState &s)
{
	LightState &other = light_state[&s == &light_state[0]];
	return other.map ? &other : nullptr;
}

static uint32_t
lightAt(uint32_t number)
{
	return LIGHT_AT + number * LIGHT_PICTURES * LIGHT_ROOM;
}

static void
lightTable(const MonitorChip &g, uint32_t number, uint32_t page, uint64_t value)
{
	((volatile uint64_t *)((volatile uint8_t *)g.regs + (8u << 20)))[(lightAt(number) >> 12) + page] = value;
}

static void
lightForget(const MonitorChip &g)
{
	OSSynchronizeIO();
	(void)((volatile uint64_t *)((volatile uint8_t *)g.regs + (8u << 20)))[LIGHT_AT >> 12];
	g.write(0x101008, 1);
	(void)g.read(0x101008);
}

// The table's place of the pictures' pages, counted one picture after the other.
static uint32_t
lightPage(const LightState &s, uint32_t i)
{
	return i / s.pages * (LIGHT_ROOM >> 12) + i % s.pages;
}

// Everything off, in the reverse order. Also after a start that stopped half way.
static void
lightOff(LightState &s)
{
	if (s.map == nullptr || s.stuck) {
		return;
	}
	const MonitorChip g = {(volatile uint32_t *)s.map->getVirtualAddress()};
	const uint32_t o = s.number * 0x1000, buffer = 0x64300 + s.port * 0x100, select = 0x4610c + s.port * 4;
	LightShared &both = light_shared;
	const bool last = lightOther(s) == nullptr;
	outsideClose(s.number);
	if (s.lit) {
		const uint8_t rest = 2;
		g.write(C_PLANE + o, 0);
		g.write(C_PLANE + o + 0x1c, 0);
		IOSleep(50);                                    // at least one whole picture
		g.write(C_CONF + o, g.read(C_CONF + o) & ~BIT31);
		const bool stopped = lightWait(g, C_CONF + o, BIT30, 0, 100000);
		if (!stopped) {         // it may still read the picture: its memory, clock and power stay until the next start
			s.stuck = true;
			blade_say("blade-light: the pipe does not stop (%#x), all is kept as it is\n", g.read(C_CONF + o));
			return;
		}
		outsideDrop(s.number);
		g.write(C_FUNC + o + 4, 0);
		g.write(C_FUNC + o, 0);
		if (!s.gone) {
			monitorTell(g, s.port, 0x600, 1, &rest);
		}
		g.write(buffer, g.read(buffer) & ~BIT31);
		g.write(C_TRAIN + o, g.read(C_TRAIN + o) & ~BIT31);
		const bool idle = lightWait(g, buffer, 1u << 7, 1u << 7, 1000);
		g.write(C_CLOCK + s.number * 4, 0);
		blade_say("blade-light: off, pipe stopped %d, port idle %d\n", stopped, idle);
	}
	if (s.gate) {
		g.write(CLOCK_GATES, g.read(CLOCK_GATES) | 1u << (12 + s.port));
		g.write(select, 0);
	}
	if (last && both.clock) {
		g.write(TBT_CLOCK, g.read(TBT_CLOCK) & ~BIT31);
		lightWait(g, TBT_CLOCK, BIT30, 0, 1000);
		g.write(TBT_CLOCK, g.read(TBT_CLOCK) & ~(1u << 27));
		lightWait(g, TBT_CLOCK, 1u << 26, 0, 1000);
	}
	if (s.planned) {
		g.write(C_PLANE + o + 0xfc, 0);
		for (uint32_t i = 0; i < 8; i++) {
			g.write(C_PLANE + o + 0xc0 + i * 4, 0);
		}
	}
	if (last && both.slice) {
		g.write(SLICE_2, g.read(SLICE_2) & ~BIT31);
		lightWait(g, SLICE_2, BIT30, 0, 1000);
	}
	if (s.entries != nullptr) {
		for (uint32_t i = 0; i < s.pages * s.pictures; i++) {
			lightTable(g, s.number, lightPage(s, i), s.entries[i]);
		}
		lightForget(g);
		IOFree(s.entries, s.pages * s.pictures * sizeof(uint64_t));
	}
	for (IOBufferMemoryDescriptor *&picture : s.picture) {
		if (picture != nullptr) {
			picture->complete();
			picture->release();
		}
	}
	if (s.well) {
		g.write(WELLS_AUX, g.read(WELLS_AUX) & ~(2u << (9 + s.port) * 2));
		IOSleep(2);
	}
	if (s.asked) {
		g.write(0x64310 + s.port * 0x100, s.aux & ~(AUX_BUSY | AUX_DONE | AUX_LATE | AUX_BAD));
	}
	if (s.deep) {
		g.write(WELLS, g.read(WELLS) & ~(2u << 8));
	}
	if (last && both.ready) {
		g.write(HOT_TBT, both.dock_tbt);
		g.write(HOT_TC, both.dock_tc);
		g.write(0x44478, 0x003f003f);
		g.write(0x44474, both.mask);
		if (both.held) {
			monitorAwake(g, false);
		}
		bzero(&both, sizeof(both));
	}
	s.map->release();
	s.pci->release();
	bzero(&s, sizeof(s));
}

// The pictures' memory, drawn, and in the chip's table. The chip reads a little past the end: those pages show the last one again.
static bool
lightPicture(LightState &s, const MonitorChip &g, const LightTiming &t, uint32_t row, uint32_t pictures)
{
	const uint32_t size = (row * t.down + 4095) & ~4095u, shown = size / 4096, pages = shown + LIGHT_AHEAD;
	if (pages * 4096 > LIGHT_ROOM) {
		return false;
	}
	for (uint32_t p = 0; p < pictures; p++) {
		IOBufferMemoryDescriptor *made = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task,
		    (IOOptionBits)kIODirectionInOut | kIOMapWriteCombineCache, size, 4096);
		if (made == nullptr) {
			return false;
		}
		if (made->prepare() != kIOReturnSuccess) {
			made->release();
			return false;
		}
		s.picture[p] = made;
		uint8_t *at = (uint8_t *)made->getBytesNoCopy();
		if (pictures == 1) {
			for (uint32_t y = 0; y < t.down; y++) {
				for (uint32_t x = 0; x < t.across; x++) {
					((uint32_t *)(at + y * row))[x] = lightDot(x, y, t.across, t.down);
				}
			}
		} else {
			bzero(at, size);
		}
		for (uint32_t i = 0; i < shown; i++) {
			const uint64_t physical = made->getPhysicalSegment(i * 4096, nullptr, kIOMemoryMapperNone);
			if (!physical || (physical & 4095) || physical >= 0x8000000000ULL) {
				return false;
			}
		}
	}
	uint64_t *entries = (uint64_t *)IOMalloc(pages * pictures * sizeof(uint64_t));
	if (entries == nullptr) {
		return false;
	}
	s.pages = pages;
	s.pictures = pictures;
	for (uint32_t i = 0; i < pages * pictures; i++) {
		entries[i] = ((volatile uint64_t *)((volatile uint8_t *)g.regs + (8u << 20)))[(lightAt(s.number) >> 12) + lightPage(s, i)];
	}
	s.entries = entries;
	for (uint32_t i = 0; i < pages * pictures; i++) {
		const uint32_t page = i % pages;
		lightTable(g, s.number, lightPage(s, i), s.picture[i / pages]->getPhysicalSegment((page < shown ? page : shown - 1) * 4096, nullptr, kIOMemoryMapperNone) | 1);
	}
	__asm__ volatile("mfence" ::: "memory");
	lightForget(g);
	return true;
}

static bool
lightTrain(const LightState &s, const MonitorChip &g, const LightLink &l, const uint8_t caps[16])
{
	const uint32_t port = s.port, o = s.number * 0x1000;
	const uint32_t buffer = 0x64300 + port * 0x100, base = BIT31 | (l.framing ? 1u << 18 : 0);
	uint8_t set[4] = {}, status[6] = {}, before[2] = {0xff, 0xff};
	const uint8_t awake = 1, speed[2] = {(uint8_t)l.code, (uint8_t)(l.lanes | (l.framing ? 0x80 : 0))}, spread[2] = {0, 1};
	const uint32_t rest = caps[0x0e] & 0x7f, pause = rest > 4 ? 4 : rest;     // of 4 ms
	uint32_t last = 0, same = 1;
	bool clock = false, all = false;

	if (monitorTell(g, port, 0x600, 1, &awake) != 0) {
		blade_say("blade-light: the monitor does not wake\n");
		return false;
	}
	IOSleep(2);
	if (monitorTell(g, port, 0x107, 2, spread) != 0 || monitorTell(g, port, 0x100, 2, speed) != 0) {
		blade_say("blade-light: the monitor does not take the speed\n");
		return false;
	}
	g.write(C_TRAIN + o, base);                                 // pattern 1
	(void)g.read(C_TRAIN + o);
	g.write(buffer, (g.read(buffer) & (1u << 16 | 1u << 4)) | BIT31 | (l.lanes - 1) << 1);
	if (!lightWait(g, buffer, 1u << 7, 0, 3000)) {
		blade_say("blade-light: the port does not start (%#x)\n", g.read(buffer));
		return false;
	}
	uint8_t begin[5] = {0x21, 0, 0, 0, 0};
	if (monitorTell(g, port, 0x102, 1 + l.lanes, begin) != 0) {
		return false;
	}
	for (int go = 0; go < 80 && !clock; go++) {
		if (pause && caps[0] < 0x14) {
			IOSleep(pause * 4);
		} else {
			IODelay(200);
		}
		if (monitorAsk(g, port, AUX_NATIVE_READ, 0x202, 6, status, 0, &last) != 6) {
			break;
		}
		clock = lightClockRight(status, l.lanes);
		if (clock || same == 5 || (set[0] & 4)) {
			break;
		}
		lightAdjust(status, l.lanes, set);
		same = before[0] == status[4] && before[1] == status[5] ? same + 1 : 1;
		before[0] = status[4];
		before[1] = status[5];
		if (monitorTell(g, port, 0x103, l.lanes, set) != 0) {
			break;
		}
	}
	blade_say("blade-light: port %#x clock %#x select %#x gates %#x function %#x train %#x, pause %u\n", g.read(buffer), g.read(TBT_CLOCK),
	    g.read(0x4610c + port * 4), g.read(CLOCK_GATES), g.read(C_FUNC + o), g.read(C_TRAIN + o), rest);
	blade_say("blade-light: clock %d, status %02x %02x %02x asks %02x %02x\n", clock, status[0], status[1], status[2], status[4], status[5]);
	if (clock) {
		g.write(C_TRAIN + o, base | (l.third ? 4u : 1u) << 8);
		begin[0] = l.third ? 0x23 : 0x22;
		for (uint32_t i = 0; i < 4; i++) {
			begin[1 + i] = set[i];
		}
		if (monitorTell(g, port, 0x102, 1 + l.lanes, begin) != 0) {
			return false;
		}
		for (int go = 0; go < 6 && !all; go++) {
			if (pause) {
				IOSleep(pause * 4);
			} else {
				IODelay(400);
			}
			if (monitorAsk(g, port, AUX_NATIVE_READ, 0x202, 6, status, 0, &last) != 6 || !lightClockRight(status, l.lanes)) {
				break;
			}
			all = lightAllRight(status, l.lanes);
			if (!all) {
				lightAdjust(status, l.lanes, set);
				if (monitorTell(g, port, 0x103, l.lanes, set) != 0) {
					break;
				}
			}
		}
		blade_say("blade-light: lanes %d, status %02x %02x %02x\n", all, status[0], status[1], status[2]);
	}
	g.write(C_TRAIN + o, base | 2u << 8);                       // idle
	const bool idle = lightWait(g, C_TRAINED + o, 1u << 25, 1u << 25, 2000);
	const uint8_t end = 0;
	const bool told = monitorTell(g, port, 0x102, 1, &end) == 0;
	g.write(C_TRAIN + o, base | 3u << 8);                       // the picture's own data from now on
	blade_say("blade-light: idle %d, end %d\n", idle, told);
	return all && told;
}

// go = false: only says what it would do; nothing but the side channel is used. screen: for macOS (outside.inc) in place of the test picture.
// again: asked over and over while no monitor is there, so that is not news. port: where to begin looking, then the one it took.
// slow: 60 pictures a second. kIOReturnNoBandwidth: the line is too slow (the dock gives a second monitor what the first leaves).
static IOReturn
lightOn(LightState &s, bool go, bool screen, bool again, uint32_t *port, bool slow)
{
	LightShared &both = light_shared;
	const LightState *const other = lightOther(s);
	if (s.map != nullptr) {
		return kIOReturnBusy;
	}
	OSDictionary *match = IOService::serviceMatching("IOPCIDevice");
	OSString *number = OSString::withCString("0x9a498086");
	match->setObject("IOPCIMatch", number);
	number->release();
	OSIterator *found = IOService::getMatchingServices(match);
	match->release();
	s.pci = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr;
	if (s.pci != nullptr) {
		s.pci->retain();
	}
	OSSafeReleaseNULL(found);
	s.map = s.pci ? s.pci->mapDeviceMemoryWithIndex(0, kIOMapInhibitCache) : nullptr;
	if (s.map == nullptr || s.map->getLength() != 16u << 20) {
		OSSafeReleaseNULL(s.map);
		OSSafeReleaseNULL(s.pci);
		return kIOReturnNotFound;
	}
	const MonitorChip g = {(volatile uint32_t *)s.map->getVirtualAddress()};
	s.number = (uint32_t)(&s - light_state);
	const uint32_t o = s.number * 0x1000;
	if (!both.ready) {
		both.ready = true;
		both.dock_tbt = g.read(HOT_TBT);
		both.dock_tc = g.read(HOT_TC);
		both.mask = g.read(0x44474);
		g.write(0x44474, ~0u);
		both.held = monitorAwake(g, true);
		g.write(HOT_TBT, both.dock_tbt | 0x8888);
		g.write(HOT_TC, both.dock_tc | 0x8888);
		IOSleep(200);
	}
	const uint32_t state = g.read(HOT_STATE);
	s.port = *port;
	while (s.port < MONITOR_PORTS && (!(state >> s.port & 1) || (other && other->port == s.port))) {
		s.port++;
	}
	if (!both.held || s.port == MONITOR_PORTS) {
		if (!again) {
			blade_say("blade-light: no monitor over Thunderbolt (state %#x, awake %d)\n", state, both.held);
		}
		s.port = 0;
		lightOff(s);
		return kIOReturnNoDevice;
	}
	*port = s.port;
	const uint32_t control = 0x64310 + s.port * 0x100, buffer = 0x64300 + s.port * 0x100, well = (9 + s.port) * 2;
	s.aux = g.read(control);
	s.asked = true;
	if (s.number && !(g.read(WELLS) >> 8 & 1)) {            // pipe D has a power well of its own (PW_5), off until now
		if (g.read(PARTS_MISSING) >> 22 & 1) {
			blade_say("blade-light: this chip has no fourth pipe\n");
			lightOff(s);
			return kIOReturnUnsupported;
		}
		s.deep = true;
		g.write(WELLS, g.read(WELLS) | 2u << 8);
		if (!lightWait(g, WELLS, 1u << 8, 1u << 8, 1000) || !lightWait(g, FUSES, 1u << 22, 1u << 22, 1000)) {
			blade_say("blade-light: pipe D gets no power (%#x, %#x)\n", g.read(WELLS), g.read(FUSES));
			lightOff(s);
			return kIOReturnTimeout;
		}
		g.write(0x44434, ~0u);                          // no interrupts from it
	}

	// Is all of it free, and as this code knows it?
	bool free = !(s.aux & AUX_BUSY) && (g.read(WELLS) & 0x55) == 0x55 && !(g.read(C_CONF + o) >> 30) && !(g.read(C_FUNC + o) >> 31) && !(g.read(C_TRAIN + o) >> 31) &&
	    !(g.read(0x71008) >> 30) && (other || !(g.read(0x73008 - o) >> 30)) && !(g.read(buffer) >> 31) && !g.read(0x72080 + o) && !(g.read(0x69180) >> 31) && !(g.read(0x69280) >> 31);
	for (uint32_t i = 0; i < 7; i++) {
		free = free && !(g.read(C_PLANE + o + i * 0x100) >> 31);
	}
	const uint32_t part = g.read(0x7027c), pointer = g.read(0x7017c);         // the built-in screen's: blocks 0 to 1023 at most
	free = free && (g.read(SLICE_1) >> 30 & 1) && (part >> 16 & 0x7ff) < 1024 && (pointer >> 16 & 0x7ff) < 1024;
	for (uint32_t i = 1; i < 7; i++) {
		free = free && !(g.read(0x70180 + i * 0x100) >> 31);            // no other layer of it
	}
	const uint32_t core = (g.read(0x46000) & 0x7ff) * 500 + 1000, crystal = g.read(0x51004) >> 29, tbt = g.read(TBT_CLOCK);
	blade_say("blade-light: port %u pipe %c free %d; wells %#x pipe %#x %#x %#x buffer %#x slices %#x %#x parts %#x %#x core %u kHz crystal %u clock %#x %#x %#x gates %#x\n",
	    s.port, 'C' + s.number, free, g.read(WELLS), g.read(C_CONF + o), g.read(C_FUNC + o), g.read(C_TRAIN + o), g.read(buffer), g.read(SLICE_1), g.read(SLICE_2), part, pointer,
	    core, crystal, tbt, g.read(TBT_CLOCK0), g.read(TBT_CLOCK1), g.read(CLOCK_GATES));
	blade_say("blade-light: built-in plane %#x colour %#x misc %#x chicken %#x credits %#x line %#x marks %#x %#x speed change %#x\n", g.read(0x70180),
	    g.read(0x701cc), g.read(0x70030), g.read(0x70038), g.read(0x7003c), g.read(0x45270), g.read(0x70240), g.read(0x70244), g.read(0x70258));

	if (!free) {
		s.aux &= ~AUX_BUSY;
		lightOff(s);
		return kIOReturnUnsupported;
	}
	s.well = !(g.read(WELLS_AUX) >> (well + 1) & 1);
	g.write(control, (s.aux & ~(AUX_BUSY | AUX_DONE | AUX_LATE | AUX_BAD)) | AUX_THUNDER);
	g.write(WELLS_AUX, g.read(WELLS_AUX) | 2u << well);
	bool right = crystal <= 2 && lightWait(g, WELLS_AUX, 1u << well, 1u << well, 20000);
	uint8_t caps[16] = {}, edid[128] = {};
	uint32_t last = 0;
	LightTiming t = {};
	LightLink l = {};
	right = right && monitorAsk(g, s.port, AUX_NATIVE_READ, 0, 16, caps, 0, &last) == 16 && monitorDescription(g, s.port, edid) == 128 && monitorRead(edid).right;
	right = right && lightTiming(edid, &t) && (!slow || lightSlower(&t));
	const bool wide = right && lightLink(caps, t.khz, &l), narrow = right && !wide && l.lanes && l.code;
	right = wide && t.khz <= core * 2;
	const uint32_t row = (t.across * 4 + 63) & ~63u;
	const supply_screen supply = {t.khz, t.across_all, t.down_all - t.down};
	const uint32_t mark = right ? supply_level(&supply, t.across, LIGHT_BLOCKS, 40) : 0;
	blade_say("blade-light: %ux%u (%ux%u) %u kHz, sync %u-%u %u-%u up %d %d; speed %#x x %u, third %d framing %d, m/n %#x/%#x %#x/%#x, mark %#x, right %d\n",
	    t.across, t.down, t.across_all, t.down_all, t.khz, t.sync_at, t.sync_end, t.down_sync_at, t.down_sync_end, t.sync_up, t.down_sync_up, l.code,
	    l.lanes, l.third, l.framing, l.data_m, l.data_n, l.link_m, l.link_n, mark, right);
	if (!right || !mark || !go) {
		lightOff(s);
		return right && mark ? kIOReturnSuccess : narrow ? kIOReturnNoBandwidth : kIOReturnUnsupported;
	}
	if (!lightPicture(s, g, t, row, screen ? LIGHT_PICTURES : 1)) {
		blade_say("blade-light: no memory for the picture\n");
		lightOff(s);
		return kIOReturnNoMemory;
	}

	// the second half of the picture buffer
	if (!(g.read(SLICE_2) >> 30 & 1)) {
		both.slice = true;
		g.write(SLICE_2, (g.read(SLICE_2) & ~(31u << 19)) | 8u << 19 | BIT31);
		right = lightWait(g, SLICE_2, BIT30, BIT30, 1000);
	}
	// the Thunderbolt clock
	if (right && !(tbt >> 30 & 1)) {
		both.clock = true;
		g.write(TBT_CLOCK, g.read(TBT_CLOCK) | 1u << 27);
		right = lightWait(g, TBT_CLOCK, 1u << 26, 1u << 26, 1000);
		if (right) {
			g.write(TBT_CLOCK0, crystal == 0 ? 0x4000u << 10 | 0x43 : 0x3000u << 10 | 0x54);
			g.write(TBT_CLOCK1, 0);
			(void)g.read(TBT_CLOCK1);
			g.write(TBT_CLOCK, g.read(TBT_CLOCK) | BIT31);
			right = lightWait(g, TBT_CLOCK, BIT30, BIT30, 1000);
		}
	}
	if (!right) {
		blade_say("blade-light: slice %#x or clock %#x did not come on\n", g.read(SLICE_2), g.read(TBT_CLOCK));
		lightOff(s);
		return kIOReturnTimeout;
	}
	s.gate = true;
	g.write(0x4610c + s.port * 4, (l.code == 6 ? 0xcu : l.code == 0x0a ? 0xdu : 0xeu) << 28);
	g.write(CLOCK_GATES, g.read(CLOCK_GATES) & ~(1u << (12 + s.port)));
	const uint32_t which = 4 + s.port;                      // the port's number and one: TC1 is 3
	g.write(C_CLOCK + s.number * 4, which << 28);
	const uint32_t function = which << 27 | 2u << 24 | (t.down_sync_up ? 1u << 17 : 0) | (t.sync_up ? 1u << 16 : 0) | (l.lanes - 1) << 1;
	g.write(C_FUNC + o, function);
	s.lit = true;
	if (!lightTrain(s, g, l, caps)) {
		lightOff(s);
		return kIOReturnNotReady;
	}

	g.write(C_SIZE + o, (t.across - 1) << 16 | (t.down - 1));
	g.write(C_MISC + o, 1u << 8);
	g.write(C_DATA_M + o, 63u << 25 | l.data_m);
	g.write(C_DATA_M + o + 4, l.data_n);
	g.write(C_DATA_M + o + 0x10, l.link_m);
	g.write(C_DATA_M + o + 0x14, l.link_n);
	g.write(C_HTOTAL + o + 0x28, 0);
	g.write(C_HTOTAL + o, (t.across_all - 1) << 16 | (t.across - 1));
	g.write(C_HTOTAL + o + 4, (t.across_all - 1) << 16 | (t.across - 1));
	g.write(C_HTOTAL + o + 8, (t.sync_end - 1) << 16 | (t.sync_at - 1));
	g.write(C_HTOTAL + o + 0xc, (t.down_all - 1) << 16 | (t.down - 1));
	g.write(C_HTOTAL + o + 0x10, (t.down_all - 1) << 16 | (t.down - 1));
	g.write(C_HTOTAL + o + 0x14, (t.down_sync_end - 1) << 16 | (t.down_sync_at - 1));
	g.write(C_HTOTAL + o + 0x2c, 0);
	g.write(C_DELAY + s.number * 0x10, g.read(C_DELAY + s.number * 0x10) & ~(3u << 27));
	g.write(C_CONF + o, 0);
	g.write(C_MSA + o, 1u << 5 | 1);                            // 8 bits a colour, one clock
	g.write(0x4b480 + s.number * 0x800, 0);                                    // no colour tables
	g.write(0x49228 + s.number * 0x100, 0);
	g.write(0x72034 + o, 0);
	g.write(C_LINE_TIME + s.number * 4, (t.across_all * 8000 + t.khz / 2) / t.khz);
	g.write(C_CHICKEN + o, g.read(C_CHICKEN + o) | 1u << 7 | 1u << 15);
	g.write(C_CREDIT + o, 16u << 20 | 1u << 17 | 1u << 16 | 2u << 14 | 12u << 8 | 2);
	s.planned = true;
	g.write(C_PLANE + o + 0xfc, (1023 + (s.number + 1) * LIGHT_BLOCKS) << 16 | (1024 + s.number * LIGHT_BLOCKS));
	g.write(0x7217c + o, 0);
	g.write(C_PLANE + o + 0xc0, mark);
	for (uint32_t i = 1; i < 8; i++) {
		g.write(C_PLANE + o + 0xc0 + i * 4, i < 6 ? mark & ~BIT31 : 0);
	}
	g.write(C_PLANE + o + 0xe8, 0);
	g.write(C_FUNC + o + 4, 0);
	g.write(C_FUNC + o, function | BIT31);
	g.write(C_CONF + o, BIT31);
	const bool runs = lightWait(g, C_CONF + o, BIT30, BIT30, 100000);
	if (!runs) {
		blade_say("blade-light: the pipe does not run (%#x)\n", g.read(C_CONF + o));
		lightOff(s);
		return kIOReturnTimeout;
	}
	g.write(C_STATUS + o, BIT31);

	g.write(C_PLANE + o + 0x08, row / 64);
	g.write(C_PLANE + o + 0x0c, 0);
	g.write(C_PLANE + o + 0x10, (t.down - 1) << 16 | (t.across - 1));
	g.write(C_PLANE + o + 0x18, 0);
	g.write(C_PLANE + o + 0x20, 0);
	g.write(C_PLANE + o + 0x24, 0);
	g.write(C_PLANE + o + 0x4c, g.read(0x701cc));
	g.write(C_PLANE + o, 0x84000008);                           // as the built-in screen's: 32 bits, in rows
	g.write(C_PLANE + o + 0x1c, lightAt(s.number));
	IOSleep(50);
	const uint32_t dry_first = g.read(C_STATUS + o) >> 31;
	g.write(C_STATUS + o, BIT31);
	const uint32_t first = g.read(C_FRAMES + o);
	IOSleep(screen ? 200 : 1000);
	const uint32_t pictures = g.read(C_FRAMES + o) - first, dry = g.read(C_STATUS + o) >> 31;
	uint8_t status[6] = {};
	monitorAsk(g, s.port, AUX_NATIVE_READ, 0x202, 6, status, 0, &last);
	blade_say("blade-light: ON, %u pictures in %u ms, dry %u then %u, live %#x, link %02x %02x %02x, function %#x plane %#x buffer %#x\n", pictures, screen ? 200 : 1000, dry_first, dry,
	    g.read(C_PLANE + o + 0x2c), status[0], status[1], status[2], g.read(C_FUNC + o), g.read(C_PLANE + o), g.read(buffer));
	const bool works = pictures && lightAllRight(status, l.lanes);
	if (screen && !works) {
		lightOff(s);
	} else if (screen) {
		outsideOpen(s.number, t, row, edid);
	}
	return works ? kIOReturnSuccess : kIOReturnError;
}

// The first monitor whose line carries its own speed; else the first one at 60 pictures a second.
static IOReturn
lightBest(LightState &s, bool go, bool screen, bool again)
{
	IOReturn first = kIOReturnNoDevice;
	for (uint32_t slow = 0; slow < 2; slow++) {
		for (uint32_t port = 0; port < MONITOR_PORTS; port++) {
			const IOReturn result = lightOn(s, go, screen, again || slow || port, &port, slow);
			if (result == kIOReturnNoDevice) {
				break;
			}
			if (result != kIOReturnNoBandwidth && result != kIOReturnUnsupported) {
				return result;
			}
			if (first == kIOReturnNoDevice) {
				first = result;
			}
		}
	}
	return first;
}

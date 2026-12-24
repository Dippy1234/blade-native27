// The lit outside monitors as screens for macOS, each: three pictures that the chip turns between, and a watch for the dock's plug.
// BladeMetal (metal/kext/BladeOutside.cpp) makes the screens of it. Both are offered to macOS at its start, dark, so that monitors can come and go;
// not in Diagnose Mode (-v) and not with blade-outside=0. tools/thunderbolt.sh screen does it by hand.
// The monitor goes (plug, its own switch): first macOS's pictures are refused, then macOS is told, then all is switched off.
enum : uint32_t { WINDOW_AT = 0x08000000, WINDOW_SIZE = 0x03000000, OUTSIDE_LINE = 0x72000,
	DIRECT_AT = 0x80000000, DIRECT_PLACES = 4, DIRECT_OLD = 120 };

// macOS's own pictures in the chip's table, behind ours. Each keeps its memory until the chip has left it, whatever macOS does meanwhile.
struct DirectPlace {
	IOMemoryDescriptor *memory;
	uint64_t base, bytes;
	uint32_t used;
};

struct OutsideState {
	IOLock *lock;
	IOMemoryMap *map;                       // the chip's registers, kept: macOS may ask at any moment
	uint32_t told, drawing, shown, dry;
	uint32_t told_row;                      // the line length that belongs to `told`, in 64 bytes
	DirectPlace places[DIRECT_PLACES];
	bool open, dark, wanted, asleep;
	uint64_t nowhere;                       // the page behind the window, as the picture table wants it
	uint32_t failures;
	BladeOutsideScreen screen;
	void (*changed)(void *);
	void *who;
};
static OutsideState outside_state[LIGHTS];
static IOService *outside_chip;            // the graphics chip, kept
static uint32_t outside_plugs[2];          // how the firmware had the plug detection
static bool outside_plugs_on;

static MonitorChip
outsideChip(void)
{
	return {(volatile uint32_t *)outside_state[0].map->getVirtualAddress()};
}

static void
outsideClose(uint32_t number)
{
	OutsideState &o = outside_state[number];
	if (o.lock == nullptr) {
		return;
	}
	IOLockLock(o.lock);
	o.open = false;
	while (o.drawing) {
		IOLockSleep(o.lock, &o.drawing, THREAD_UNINT);
	}
	IOLockUnlock(o.lock);
}

static void
outsideOpen(uint32_t number, const LightTiming &t, uint32_t row, const uint8_t edid[128])
{
	OutsideState &o = outside_state[number];
	const uint8_t *d = edid + 54;
	IOLockLock(o.lock);
	o.screen.timing = t;
	o.screen.row = row;
	o.screen.wide_mm = d[12] | (d[14] & 0xf0u) << 4;
	o.screen.high_mm = d[13] | (d[14] & 15u) << 8;
	memcpy(o.screen.edid, edid, 128);
	lightNameless(o.screen.edid);
	o.told = lightAt(number);
	o.told_row = row / 64;
	o.drawing = o.shown = o.dry = 0;
	o.dark = false;
	o.open = true;
	IOLockUnlock(o.lock);
}

static bool
outsideScreen(uint32_t number, BladeOutsideScreen *to)
{
	OutsideState &o = outside_state[number];
	IOLockLock(o.lock);
	const bool open = o.open;
	if (open && to) {
		*to = o.screen;
	}
	IOLockUnlock(o.lock);
	return open;
}

// The chip's live address can change to the one it was told at any moment: neither is free.
static uint8_t *
outsideBegin(uint32_t number, uint32_t across, uint32_t down, uint32_t *row)
{
	OutsideState &o = outside_state[number];
	const uint32_t at_pipe = number * 0x1000;
	uint8_t *to = nullptr;
	IOLockLock(o.lock);
	if (o.open && !o.drawing && across == o.screen.timing.across && down == o.screen.timing.down) {
		const uint32_t live = outsideChip().read(C_PLANE + at_pipe + 0x2c) & ~4095u;
		for (uint32_t i = 0; i < LIGHT_PICTURES && !to; i++) {
			const uint32_t at = lightAt(number) + i * LIGHT_ROOM;
			if (at != live && at != o.told) {
				to = (uint8_t *)light_state[number].picture[i]->getBytesNoCopy();
				if (to) {
					o.drawing = at;
					*row = o.screen.row;
				}
			}
		}
	}
	IOLockUnlock(o.lock);
	return to;
}

static bool outside_direct = true;         // blade-direct=0 and tools/thunderbolt.sh copy: everything is copied

static uint32_t
directAt(uint32_t number, uint32_t place)
{
	return DIRECT_AT + (number * DIRECT_PLACES + place) * LIGHT_ROOM;
}

static volatile uint64_t *
directTable(uint32_t at)
{
	return (volatile uint64_t *)((volatile uint8_t *)outside_state[0].map->getVirtualAddress() + (8u << 20)) + (at >> 12);
}

// With the lock held, and only when the chip neither shows it nor was told to.
static void
directFree(uint32_t number, uint32_t place)
{
	DirectPlace &p = outside_state[number].places[place];
	if (p.memory == nullptr) {
		return;
	}
	volatile uint64_t *const table = directTable(directAt(number, place));
	for (uint32_t i = 0; i < LIGHT_ROOM >> 12; i++) {
		table[i] = outside_state[0].nowhere;
	}
	lightForget(outsideChip());
	p.memory->complete();
	p.memory->release();
	p = {};
}

// With the lock held: all that the chip is done with, or of those only what was not shown for `old` pictures.
static void
directSweep(uint32_t number, uint32_t old)
{
	OutsideState &o = outside_state[number];
	const uint32_t live = outsideChip().read(C_PLANE + number * 0x1000 + 0x2c) & ~4095u;
	for (uint32_t i = 0; i < DIRECT_PLACES; i++) {
		if (o.places[i].memory != nullptr && directAt(number, i) != live && directAt(number, i) != o.told && o.shown - o.places[i].used >= old) {
			directFree(number, i);
		}
	}
}

// The pipe has stopped: nothing is read any more.
static void
outsideDrop(uint32_t number)
{
	OutsideState &o = outside_state[number];
	if (o.lock == nullptr) {
		return;
	}
	IOLockLock(o.lock);
	for (uint32_t i = 0; i < DIRECT_PLACES; i++) {
		directFree(number, i);
	}
	IOLockUnlock(o.lock);
}

// With the lock held: the chip turns to o.told at its next refresh. The line length waits in the chip for the address.
static void
outsideTurn(uint32_t number)
{
	const OutsideState &o = outside_state[number];
	const uint32_t at_pipe = number * 0x1000;
	__asm__ volatile("mfence" ::: "memory");
	if (!o.dark) {
		const MonitorChip g = outsideChip();
		g.write(C_PLANE + at_pipe + 0x08, o.told_row);
		g.write(C_PLANE + at_pipe + 0x1c, o.told);
	}
}

static void
outsideDryLook(uint32_t number)
{
	const uint32_t at_pipe = number * 0x1000;
	OutsideState &o = outside_state[number];
	const MonitorChip g = outsideChip();
	if (g.read(C_STATUS + at_pipe) >> 31) {
		g.write(C_STATUS + at_pipe, BIT31);
		o.dry++;
		if (!(o.dry & (o.dry - 1))) {
			blade_say("blade-outside: screen %u ran dry %u times in %u pictures\n", number + 1, o.dry, o.shown);
		}
	}
}

static bool
outsideDirect(uint32_t number, void *from, uint64_t base, uint32_t across, uint32_t down, uint64_t row)
{
	OutsideState &o = outside_state[number];
	IOMemoryDescriptor *const memory = (IOMemoryDescriptor *)from;
	const uint64_t bytes = (row * down + 4095) & ~4095ULL, behind = (uint64_t)LIGHT_AHEAD << 12;
	if (!outside_direct || memory == nullptr || (base & 4095) || (row & 63) || row < (uint64_t)across * 4 || row > 32768 ||
	    bytes + behind > LIGHT_ROOM || base + bytes > memory->getLength()) {
		return false;
	}
	bool right = false;
	IOLockLock(o.lock);
	if (o.open && !o.drawing && across == o.screen.timing.across && down == o.screen.timing.down) {
		const uint32_t live = outsideChip().read(C_PLANE + number * 0x1000 + 0x2c) & ~4095u;
		uint32_t place = DIRECT_PLACES, oldest = DIRECT_PLACES;
		for (uint32_t i = 0; i < DIRECT_PLACES; i++) {
			const DirectPlace &p = o.places[i];
			if (p.memory == memory && p.base == base && p.bytes == bytes) {
				place = i;
			}
			if (directAt(number, i) != live && directAt(number, i) != o.told && (oldest == DIRECT_PLACES ||
			    (o.places[oldest].memory != nullptr && (p.memory == nullptr || o.shown - p.used > o.shown - o.places[oldest].used)))) {
				oldest = i;
			}
		}
		right = place < DIRECT_PLACES;
		if (!right && oldest < DIRECT_PLACES) {
			directFree(number, oldest);
			if (memory->prepare() == kIOReturnSuccess) {
				volatile uint64_t *const table = directTable(directAt(number, oldest));
				right = true;
				for (uint32_t i = 0; i < bytes >> 12 && right; i++) {
					const uint64_t physical = memory->getPhysicalSegment(base + i * 4096ULL, nullptr, kIOMemoryMapperNone);
					right = physical && !(physical & 4095) && physical < 0x8000000000ULL;
					table[i] = right ? physical | 1 : outside_state[0].nowhere;
				}
				for (uint32_t i = 0; i < LIGHT_AHEAD; i++) {            // the chip reads a little ahead
					table[(bytes >> 12) + i] = outside_state[0].nowhere;
				}
				lightForget(outsideChip());
				memory->retain();
				o.places[oldest] = {memory, base, bytes, o.shown};
				place = oldest;
				if (!right) {
					directFree(number, oldest);
				}
			}
		}
		if (right) {
			o.places[place].used = ++o.shown;
			o.told = directAt(number, place);
			o.told_row = (uint32_t)(row / 64);
			outsideTurn(number);
			outsideDryLook(number);
			directSweep(number, DIRECT_OLD);
		}
	}
	IOLockUnlock(o.lock);
	return right;
}

// Has the chip left the picture before? A dark or closed screen shows none.
static bool
outsideSettled(uint32_t number)
{
	OutsideState &o = outside_state[number];
	IOLockLock(o.lock);
	const bool settled = !o.open || o.dark || (outsideChip().read(C_PLANE + number * 0x1000 + 0x2c) & ~4095u) == o.told;
	IOLockUnlock(o.lock);
	return settled;
}

// WindowServer is gone: a picture of ours, and its memory is given back as soon as the chip has left it.
static void
outsideHome(uint32_t number)
{
	OutsideState &o = outside_state[number];
	IOLockLock(o.lock);
	if (o.open && o.told >= DIRECT_AT) {
		o.told = lightAt(number);
		o.told_row = o.screen.row / 64;
		outsideTurn(number);
	}
	IOLockUnlock(o.lock);
	for (uint32_t i = 0; i < 100 && !outsideSettled(number); i++) {
		IOSleep(1);
	}
	IOLockLock(o.lock);
	if (o.open && !o.dark) {                // else lightOff() does it
		directSweep(number, 0);
	}
	IOLockUnlock(o.lock);
}

static void
outsideEnd(uint32_t number, bool show)
{
	OutsideState &o = outside_state[number];
	IOLockLock(o.lock);
	if (show && o.open && o.drawing) {
		o.told = o.drawing;
		o.told_row = o.screen.row / 64;
		outsideTurn(number);
		o.shown++;
		outsideDryLook(number);
		if (!o.dark) {
			directSweep(number, 2);
		}
	}
	o.drawing = 0;
	IOLockWakeup(o.lock, &o.drawing, false);
	IOLockUnlock(o.lock);
}

static uint64_t
outsideUntil(uint32_t number, uint64_t period_ns, bool raw)
{
	const uint32_t at_pipe = number * 0x1000;
	OutsideState &o = outside_state[number];
	IOLockLock(o.lock);                     // switched off, the chip must not be asked
	const uint32_t all = o.open ? o.screen.timing.down_all : 0, down = o.screen.timing.down;
	const uint32_t line = all ? outsideChip().read(OUTSIDE_LINE + at_pipe) & 0xfffff : 0;
	IOLockUnlock(o.lock);
	if (line >= all) {
		return 0;
	}
	uint64_t left = (uint64_t)(line < down ? down - line : all - line + down) * period_ns / all;
	if (!raw && left < 1000000) {
		left += period_ns;
	}
	return left;
}

// macOS's screen sleep: black, the connection stays.
static void
outsideRest(uint32_t number, bool dark)
{
	const uint32_t at_pipe = number * 0x1000;
	OutsideState &o = outside_state[number];
	IOLockLock(o.lock);
	if (o.open && o.dark != dark) {
		const MonitorChip g = outsideChip();
		o.dark = dark;
		g.write(C_PLANE + at_pipe, dark ? 0 : 0x84000008);
		g.write(C_PLANE + at_pipe + 0x08, o.told_row);
		g.write(C_PLANE + at_pipe + 0x1c, o.told);
	}
	IOLockUnlock(o.lock);
}

static void
outsideListen(uint32_t number, void (*changed)(void *), void *who)
{
	OutsideState &o = outside_state[number];
	IOLockLock(o.lock);
	o.who = who;
	o.changed = changed;
	IOLockUnlock(o.lock);
}

static void
outsideTell(uint32_t number)
{
	OutsideState &o = outside_state[number];
	if (o.lock == nullptr) {
		return;
	}
	IOLockLock(o.lock);
	void (*const changed)(void *) = o.changed;
	void *const who = o.who;
	IOLockUnlock(o.lock);
	if (changed) {
		changed(who);                   // the screen's service is never taken away again
	}
}

// Also after a sleep: the chip forgets its table.
static void
outsideWindow(void)
{
	OutsideState &o = outside_state[0];
	volatile uint64_t *const table = (volatile uint64_t *)((volatile uint8_t *)o.map->getVirtualAddress() + (8u << 20));
	for (uint32_t i = 0; i < LIGHTS * WINDOW_SIZE >> 12; i++) {
		table[(WINDOW_AT >> 12) + i] = o.nowhere;
	}
	lightForget(outsideChip());
}

// Once, before the first picture: the locks, the registers, and the windows that go nowhere, one behind the other.
static bool
outsideReady(uint64_t *window)
{
	OutsideState &o = outside_state[0];
	static IOBufferMemoryDescriptor *nowhere;
	static uint64_t window_at;
	if (window_at) {
		*window = window_at;
		return true;
	}
	for (OutsideState &each : outside_state) {
		if (each.lock == nullptr) {
			each.lock = IOLockAlloc();
		}
		if (each.lock == nullptr) {
			return false;
		}
	}
	OSDictionary *match = IOService::serviceMatching("IOPCIDevice");
	OSString *number = OSString::withCString("0x9a498086");
	match->setObject("IOPCIMatch", number);
	number->release();
	OSIterator *found = IOService::getMatchingServices(match);
	match->release();
	IOPCIDevice *pci = found ? OSDynamicCast(IOPCIDevice, found->getNextObject()) : nullptr;
	if (pci != nullptr && o.map == nullptr) {
		o.map = pci->mapDeviceMemoryWithIndex(0, kIOMapInhibitCache);
		pci->retain();
		outside_chip = pci;
	}
	const uint64_t opening = pci ? pci->extendedConfigRead32(0x18) | (uint64_t)pci->extendedConfigRead32(0x1c) << 32 : 0;
	IODeviceMemory *memory = pci ? pci->getDeviceMemoryWithRegister(0x18) : nullptr;
	const uint64_t size = memory ? memory->getLength() : 0;
	OSSafeReleaseNULL(found);
	if (o.map == nullptr || o.map->getLength() != 16u << 20 || (opening & 6) != 4 || size < WINDOW_AT + LIGHTS * WINDOW_SIZE) {
		blade_say("blade-outside: not the chip it knows (window %#llx, %#llx bytes)\n", opening, size);
		return false;
	}
	if (nowhere == nullptr) {
		nowhere = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task, (IOOptionBits)kIODirectionInOut | kIOMapWriteCombineCache, 4096, 4096);
		if (nowhere == nullptr || nowhere->prepare() != kIOReturnSuccess) {
			OSSafeReleaseNULL(nowhere);
			return false;
		}
		bzero(nowhere->getBytesNoCopy(), 4096);
	}
	const uint64_t physical = nowhere->getPhysicalSegment(0, nullptr, kIOMemoryMapperNone);
	if (!physical || (physical & 4095) || physical >= 0x8000000000ULL) {
		return false;
	}
	// what the built-in screen shows: its picture (told, live) and its pointer
	static const uint32_t shows[] = {0x7019c, 0x701ac, 0x70084};
	for (uint32_t reg : shows) {
		const uint32_t used = outsideChip().read(reg) & ~4095u;
		if (used >= WINDOW_AT && used < WINDOW_AT + LIGHTS * WINDOW_SIZE) {
			blade_say("blade-outside: the built-in screen uses %#x, stopped\n", used);
			return false;
		}
	}
	o.nowhere = physical | 1;
	for (uint32_t i = 0; i < LIGHTS * DIRECT_PLACES * (LIGHT_ROOM >> 12); i++) {
		directTable(DIRECT_AT)[i] = o.nowhere;
	}
	outsideWindow();
	window_at = (opening & ~15ULL) + WINDOW_AT;
	*window = window_at;
	return true;
}

// Is there a monitor nobody has lit? Only the plug detection is on for this: nothing is woken while the dock is away.
static bool
outsidePlugged(void)
{
	const MonitorChip g = outsideChip();
	const uint32_t tbt = g.read(HOT_TBT), tc = g.read(HOT_TC);
	if (!outside_plugs_on) {
		outside_plugs_on = true;
		outside_plugs[0] = light_shared.ready ? light_shared.dock_tbt : tbt;
		outside_plugs[1] = light_shared.ready ? light_shared.dock_tc : tc;
	}
	if ((tbt & 0x8888) != 0x8888 || (tc & 0x8888) != 0x8888) {
		g.write(HOT_TBT, tbt | 0x8888);
		g.write(HOT_TC, tc | 0x8888);
		return false;                           // known at the next look
	}
	uint32_t there = g.read(HOT_STATE) & ((1u << MONITOR_PORTS) - 1);
	for (const LightState &s : light_state) {
		if (s.map != nullptr) {
			there &= ~(1u << s.port);
		}
	}
	return there != 0;
}

static void
outsidePlugsBack(void)
{
	if (outside_plugs_on) {
		outside_plugs_on = false;
		outsideChip().write(HOT_TBT, outside_plugs[0]);
		outsideChip().write(HOT_TC, outside_plugs[1]);
	}
}

// Under BladeThunder's lock, twice a second.
static void
outsideWatch(uint32_t number)
{
	static uint32_t turns[LIGHTS], were_missing[LIGHTS], were_bad[LIGHTS];
	OutsideState &o = outside_state[number];
	LightState &s = light_state[number];
	uint32_t &turn = turns[number], &missing = were_missing[number], &bad = were_bad[number];
	turn++;
	if (!o.wanted || o.asleep || s.stuck) {
		return;
	}
	if (s.map == nullptr) {                 // is a monitor back?
		missing = bad = 0;
		if (turn % 4) {
			return;
		}
		if (!outsidePlugged()) {
			o.failures = 0;                 // another monitor, another try
			return;
		}
		if (o.failures >= 5) {
			return;
		}
		const IOReturn now = lightBest(s, true, true, true);
		if (now == kIOReturnSuccess) {
			o.failures = 0;
			outsideTell(number);
		} else if (now != kIOReturnNoDevice && ++o.failures == 5) {
			blade_say("blade-outside: a monitor is there but does not light, given up until asked again\n");
		}
		return;
	}
	const MonitorChip g = {(volatile uint32_t *)s.map->getVirtualAddress()};
	missing = g.read(HOT_STATE) >> s.port & 1 ? 0 : missing + 1;
	if (!missing && turn % 4 == 0) {
		uint8_t status[6] = {}, lanes = 0;
		uint32_t last = 0;
		const bool heard = monitorAsk(g, s.port, AUX_NATIVE_READ, 0x202, 6, status, 0, &last) == 6 && monitorAsk(g, s.port, AUX_NATIVE_READ, 0x101, 1, &lanes, 0, &last) == 1;
		lanes &= 31;
		bad = heard && (lanes == 1 || lanes == 2 || lanes == 4) && lightAllRight(status, lanes) ? 0 : bad + 1;
	}
	if (missing >= 2 || bad >= 3) {
		blade_say("blade-outside: monitor %u is gone (%s)\n", number + 1, missing >= 2 ? "plug" : "connection");
		s.gone = missing >= 2;
		outsideClose(number);
		outsideTell(number);
		lightOff(s);
		missing = bad = 0;
	}
}

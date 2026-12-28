/*
 * The desktop's pictures: each is drawn where it cannot be seen, then the chip turns to it between two refreshes, so half a
 * picture never shows. Three of them: one on the screen, one that the chip was told to show next, one to draw.
 * boot-arg: blade-flip=0 draws into the firmware's picture as before. Display register written: 0x7019c, the picture's address.
 * debug.blade_panel_direct 1 (0 at every start; boot-arg blade-panel-direct=1): macOS's own picture is shown where it is, without a copy.
 */
struct blade_flip_calls {
	uint8_t *(*next)(void);
	void (*show)(void);
	void (*shown)(void);                    // not ours: blade_gpu.inc
	bool (*take)(void *memory, uint64_t base, uint32_t across, uint32_t down, uint64_t row);  // false: use next() and show()
	bool (*settled)(void);                  // the chip has turned to the last picture: the one before it is free
	uint64_t (*early)(void);                // tell macOS that a picture is through this many ns after it was handed in; 0: when it is
	uint32_t (*dark)(void);                 // the screen is dark: ms for each picture; 0: lit, or no such pause wanted
};
static_assert(sizeof(blade_flip_calls) == BLADE_FLIP_CALLS * sizeof(void *), "blade_metal_publish() hands over exactly these");
enum : uint32_t { FLIP_AT = 0x71000000, FLIP_STEP = 0x1000000, FLIP_AHEAD = 168 * 4096, FLIP_PICTURES = 3 };
static uint8_t *blade_flip_picture[FLIP_PICTURES];
static uint32_t blade_flip_size;               // the firmware's screen: 2560x1440 on the Blade, 2400x1600 on the Surface
static uint32_t blade_flip_told, blade_flip_drawing;
static uint32_t blade_flip_across, blade_flip_down;

// Behind the outside monitors' (thunder/kext/outside.inc: 0x80000000 to 0x90000000).
enum : uint32_t { TAKE_AT = 0x90000000, TAKE_STEP = 0x2000000, TAKE_PLACES = 4, TAKE_OLD = 120 };
static struct { IOMemoryDescriptor *memory; uint64_t base, bytes; uint32_t used; } blade_taken[TAKE_PLACES];
static uint32_t blade_taken_shown;
extern "C" { unsigned int blade_panel_direct, blade_early_done, blade_pictures_shown, blade_dark_pictures = 500; }     // the last counts up: speed_auto.h

// The chip's live address can change to the one it was told at any moment: neither is free.
static uint8_t *
blade_flip_next(void)
{
	const uint32_t live = blade_gpu_chip.read(0x701ac) & ~4095u;

	for (uint32_t i = 0; i < FLIP_PICTURES; i++) {
		const uint32_t at = FLIP_AT + i * FLIP_STEP;
		if (at != live && at != blade_flip_told) {
			blade_flip_drawing = at;
			return blade_flip_picture[i];
		}
	}
	return nullptr;
}

static void
blade_take_forget(void)
{
	OSSynchronizeIO();
	(void)*blade_gpu_chip.table(TAKE_AT);
	blade_gpu_chip.write(0x101008, 1);
	(void)blade_gpu_chip.read(0x101008);
}

// Only when the chip neither shows it nor was told to.
static void
blade_take_free(uint32_t place)
{
	auto &p = blade_taken[place];
	if (!p.memory) {
		return;
	}
	volatile uint64_t *const table = blade_gpu_chip.table(TAKE_AT + place * TAKE_STEP);
	for (uint32_t i = 0; i < TAKE_STEP >> 12; i++) {
		table[i] = gpu_scratch[0].physical | 1;
	}
	blade_take_forget();
	p.memory->complete();
	p.memory->release();
	p = {};
}

// What was not shown for `old` direct pictures; 0: all, a copy is shown now.
static void
blade_take_sweep(uint32_t old)
{
	const uint32_t live = blade_gpu_chip.read(0x701ac) & ~4095u;
	for (uint32_t i = 0; i < TAKE_PLACES; i++) {
		const uint32_t at = TAKE_AT + i * TAKE_STEP;
		if (blade_taken[i].memory && at != live && at != blade_flip_told && blade_taken_shown - blade_taken[i].used >= old) {
			blade_take_free(i);
		}
	}
}

static void
blade_flip_show(void)
{
	__asm__ volatile("mfence" ::: "memory");
	blade_flip_told = blade_flip_drawing;
	blade_pictures_shown++;
	blade_gpu_chip.write(0x70188, blade_flip_across * 4 / 64);              // waits in the chip for the address
	blade_gpu_chip.write(0x7019c, blade_flip_told);
	blade_supply_check();
	blade_take_sweep(0);
}

// All of these on the desktop's one picture thread (BladeMetal), as next() and show().
static bool
blade_flip_take(void *from, uint64_t base, uint32_t across, uint32_t down, uint64_t row)
{
	blade_gpu &g = blade_gpu_chip;
	IOMemoryDescriptor *const memory = (IOMemoryDescriptor *)from;
	const uint64_t bytes = (row * down + 4095) & ~4095ULL;

	if (!blade_panel_direct || blade_planes_off || !memory || across != blade_flip_across || down != blade_flip_down || (base & 4095) || (row & 63) ||
	    row < (uint64_t)across * 4 || row > 32768 || bytes + FLIP_AHEAD > TAKE_STEP || base + bytes > memory->getLength()) {
		return false;
	}
	const uint32_t live = g.read(0x701ac) & ~4095u;
	uint32_t place = TAKE_PLACES, oldest = TAKE_PLACES;
	for (uint32_t i = 0; i < TAKE_PLACES; i++) {
		const auto &p = blade_taken[i];
		const uint32_t at = TAKE_AT + i * TAKE_STEP;
		if (p.memory == memory && p.base == base && p.bytes == bytes) {
			place = i;
		}
		if (at != live && at != blade_flip_told && (oldest == TAKE_PLACES || (blade_taken[oldest].memory && (!p.memory ||
		    blade_taken_shown - p.used > blade_taken_shown - blade_taken[oldest].used)))) {
			oldest = i;
		}
	}
	if (place == TAKE_PLACES) {
		if (oldest == TAKE_PLACES) {
			return false;
		}
		blade_take_free(oldest);
		if (memory->prepare() != kIOReturnSuccess) {
			return false;
		}
		memory->retain();
		blade_taken[oldest] = {memory, base, bytes, blade_taken_shown};
		volatile uint64_t *const table = g.table(TAKE_AT + oldest * TAKE_STEP);
		bool right = true;
		for (uint32_t i = 0; i < bytes >> 12 && right; i++) {
			const uint64_t physical = memory->getPhysicalSegment(base + i * 4096ULL, nullptr, kIOMemoryMapperNone);
			right = physical && !(physical & 4095) && physical < 0x8000000000ULL;
			table[i] = (right ? physical : gpu_scratch[0].physical) | 1;
		}
		blade_take_forget();
		if (!right) {
			blade_take_free(oldest);
			return false;
		}
		place = oldest;
	}
	blade_taken[place].used = ++blade_taken_shown;
	blade_pictures_shown++;
	__asm__ volatile("mfence" ::: "memory");
	blade_flip_told = TAKE_AT + place * TAKE_STEP;
	g.write(0x70188, (uint32_t)(row / 64));
	g.write(0x7019c, blade_flip_told);
	blade_supply_check();
	blade_take_sweep(TAKE_OLD);
	return true;
}

// A dark screen shows none.
static bool
blade_flip_settled(void)
{
	return blade_planes_off || (blade_gpu_chip.read(0x701ac) & ~4095u) == blade_flip_told;
}

// Only with copies: a picture shown where it is may not be drawn into before the chip has left it.
static uint64_t
blade_flip_early(void)
{
	const uint32_t wish = blade_early_done;
	return !wish || blade_panel_direct ? 0 : wish < 100 ? 500000 : wish < 5000 ? wish * 1000ULL : 5000000;
}

// macOS is not told that the screen sleeps (backlight.inc) and draws on, a moving screen saver with a tenth of a processor and the graphics chip.
static uint32_t
blade_flip_dark(void)
{
	const uint32_t pause = blade_dark_pictures;
	return !blade_planes_off ? 0 : pause > 1000 ? 1000 : pause;
}

// Back to the firmware's picture, for text: shutdown and crashes. Takes no lock.
extern "C" void blade_screen_home(void);
extern "C" void
blade_screen_home(void)
{
	if (blade_gpu_chip.regs && blade_flip_told) {
		if (blade_screen_deep_stop) {
			blade_screen_no_sleep = true;
			blade_screen_deep_stop();
		}
		blade_gpu_chip.write(0x70080, 0);
		blade_gpu_chip.write(0x70084, 0);
		if (blade_planes_off) {         // else the text of a crash would stay invisible
			blade_gpu_chip.write(0x70180, blade_planes_control);
		}
		blade_gpu_chip.write(0x70188, blade_flip_across * 4 / 64);
		blade_gpu_chip.write(0x7019c, 0);
	}
}

// After blade_gpu_start(), before Metal is offered.
static bool
blade_flip_start(blade_flip_calls *calls)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t wanted = 1;

	PE_parse_boot_argn("blade-flip", &wanted, sizeof(wanted));
	if (!wanted) {
		return false;
	}
	// The firmware's one picture as found: rows of exactly width x 4 bytes, 32 bits, in rows and not in tiles, at 0, and small
	// enough that it and the chip's read-ahead fit in one step (Blade 2560x1440 = 0x9ff059f, Surface 2400x1600 = 0x95f063f).
	const uint32_t size = g.read(0x6001c), width = (size >> 16 & 0x1fff) + 1, height = (size & 0x1fff) + 1;
	blade_flip_size = width * height * 4;
	blade_flip_across = width;
	blade_flip_down = height;
	if (g.read(0x70180) != 0x84000008 || width % 16 || g.read(0x70188) != width * 4 / 64 || blade_flip_size + FLIP_AHEAD > FLIP_STEP ||
	    g.read(0x7019c) || g.read(0x701ac)) {
		blade_say("blade-flip: not the screen it knows (%#x %#x %#x), left alone\n", g.read(0x70180), size, g.read(0x70188));
		return false;
	}
	for (uint32_t i = 0; i < FLIP_PICTURES; i++) {
		IOBufferMemoryDescriptor *memory = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task,
		    (IOOptionBits)kIODirectionInOut | kIOMapWriteCombineCache, blade_flip_size, 4096);                    // kept
		if (!memory || memory->prepare() != kIOReturnSuccess) {
			blade_say("blade-flip: no memory\n");
			return false;
		}
		blade_flip_picture[i] = (uint8_t *)memory->getBytesNoCopy();
		for (uint32_t at = 0; at < blade_flip_size; at += 4096) {
			const uint64_t physical = memory->getPhysicalSegment(at, nullptr, kIOMemoryMapperNone);
			if (!physical || (physical & 4095) || physical >= 0x8000000000ULL) {
				return false;
			}
			*g.table(FLIP_AT + i * FLIP_STEP + at) = physical | 1;
		}
		for (uint32_t n = 0; n < FLIP_AHEAD / 4096; n++) {               // the chip reads a little ahead
			*g.table(FLIP_AT + i * FLIP_STEP + blade_flip_size + n * 4096) = gpu_scratch[0].physical | 1;
		}
	}
	OSSynchronizeIO();
	(void)*g.table(FLIP_AT);
	g.write(0x101008, 1);                                                   // forget old translations
	(void)g.read(0x101008);
	calls->next = blade_flip_next;
	calls->show = blade_flip_show;
	for (uint32_t i = 0; i < TAKE_PLACES * (TAKE_STEP >> 12); i++) {
		g.table(TAKE_AT)[i] = gpu_scratch[0].physical | 1;
	}
	blade_take_forget();
	calls->take = blade_flip_take;
	calls->settled = blade_flip_settled;
	calls->early = blade_flip_early;
	calls->dark = blade_flip_dark;
	PE_parse_boot_argn("blade-panel-direct", &blade_panel_direct, sizeof(blade_panel_direct));
	blade_say("blade-flip: ready, %u pictures of %ux%u\n", (uint32_t)FLIP_PICTURES, width, height);
	blade_supply_start(width * 4);
	return true;
}

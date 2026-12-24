/*
 * The desktop's pictures: each is drawn where it cannot be seen, then the chip turns to it between two refreshes, so half a
 * picture never shows. Three of them: one on the screen, one that the chip was told to show next, one to draw.
 * boot-arg: blade-flip=0 draws into the firmware's picture as before. Display register written: 0x7019c, the picture's address.
 */
struct blade_flip_calls {
	uint8_t *(*next)(void);
	void (*show)(void);
};
enum : uint32_t { FLIP_AT = 0x71000000, FLIP_STEP = 0x1000000, FLIP_AHEAD = 168 * 4096, FLIP_PICTURES = 3 };
static uint8_t *blade_flip_picture[FLIP_PICTURES];
static uint32_t blade_flip_size;               // the firmware's screen: 2560x1440 on the Blade, 2400x1600 on the Surface
static uint32_t blade_flip_told, blade_flip_drawing;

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
blade_flip_show(void)
{
	__asm__ volatile("mfence" ::: "memory");
	blade_flip_told = blade_flip_drawing;
	blade_gpu_chip.write(0x7019c, blade_flip_told);
	blade_supply_check();
}

// Back to the firmware's picture, for text: shutdown and crashes. Takes no lock.
extern "C" void blade_screen_home(void);
extern "C" void
blade_screen_home(void)
{
	if (blade_gpu_chip.regs && blade_flip_told) {
		blade_gpu_chip.write(0x70080, 0);
		blade_gpu_chip.write(0x70084, 0);
		if (blade_planes_off) {         // else the text of a crash would stay invisible
			blade_gpu_chip.write(0x70180, blade_planes_control);
		}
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
	blade_say("blade-flip: ready, %u pictures of %ux%u\n", (uint32_t)FLIP_PICTURES, width, height);
	blade_supply_start(width * 4);
	return true;
}

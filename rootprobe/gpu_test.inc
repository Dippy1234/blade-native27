// blade-gpu-test=1 (2: also at the highest clock): can this kernel make the Intel graphics run a command? Once, 45 seconds after opendirectoryd starts,
// when the login screen is up. Results go to the boot log (tools/read_log.py). Each step is logged before it is taken and
// the log has time to reach the disk, so a machine that stops still tells where.
// The screen is the firmware's: no display register is written. The last test copies its picture and paints a green square,
// 96 pixels wide, near the lower left corner. It stays until macOS draws there again.
#include <libkern/OSAtomic.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include "gpu_context.h"
// The chip: the Blade's Tiger Lake-H UHD (8086:9A60) or the Surface Laptop Studio's Tiger Lake Iris Xe (8086:9A49), the same
// generation (gfx 12) with the same registers; Mesa is told which, and reads the units from the fuses as before.
#ifdef BLADE_SURFACE
#define BLADE_GPU_ID 0x9a49
#define BLADE_GPU_MATCH "0x9a498086"
#define BLADE_GPU_NAME "8086:9a49"
#define BLADE_GPU_MODEL "Intel Iris Xe Graphics"
#else
#define BLADE_GPU_ID 0x9a60
#define BLADE_GPU_MATCH "0x9a608086"
#define BLADE_GPU_NAME "8086:9a60"
#define BLADE_GPU_MODEL "Intel UHD Graphics"
#endif
extern "C" void blade_say(const char *format, ...);

#define GPU_STEP(...) do { blade_say("gpu " __VA_ARGS__); IOSleep(3500); } while (0)
struct blade_gpu {
	volatile uint8_t *regs;
	uint32_t read(uint32_t at) { return *(volatile uint32_t *)(regs + at); }
	void write(uint32_t at, uint32_t value) { *(volatile uint32_t *)(regs + at) = value; OSSynchronizeIO(); }
	volatile uint64_t *table(uint32_t address) { return (volatile uint64_t *)(regs + (8u << 20)) + (address >> 12); }
};

static bool
blade_gpu_wake(blade_gpu &gpu, uint32_t request, uint32_t answer)
{
	gpu.write(request, GPU_MASKED_ON(1));
	for (int i = 0; i < 500; i++) {
		if (gpu.read(answer) & 1) {
			return true;
		}
		IODelay(100);
	}
	return false;
}

static void
blade_gpu_flush(volatile void *at, size_t size)
{
	__asm__ volatile("mfence" ::: "memory");
	for (uintptr_t line = (uintptr_t)at & ~63ul; line < (uintptr_t)at + size; line += 64) {
		__asm__ volatile("clflush (%0)" :: "r"(line) : "memory");
	}
	__asm__ volatile("mfence" ::: "memory");
}

// Pages of one run, in order: 0 status, 1 results, 2 ring, 3 list, 4-7 square, 8-39 context.
enum { GPU_PAGES = 40, GPU_SIDE = 64, GPU_TABLES = 32 };
enum { GPU_STORES, GPU_SQUARE, GPU_SCREEN };
#define GPU_GREEN   0xff44d62c
// Addresses in the graphics' own address space; unlike the global ones, so a mix-up cannot pass.
#define GPU_SPACE   0x140000000ULL
#define GPU_PICTURE (GPU_SPACE + (32ULL << 20))
#define GPU_TARGET  (GPU_SPACE + (64ULL << 20))
struct blade_gpu_screen { uint32_t width, height, pitch; volatile uint32_t *pixels; };

static IOBufferMemoryDescriptor *
blade_gpu_memory(uint32_t size, bool contiguous)
{
	// Never freed: the engine keeps the addresses.
	IOBufferMemoryDescriptor *memory = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
	    kIODirectionInOut | (contiguous ? kIOMemoryPhysicallyContiguous : 0), size, 0x7ffffff000ULL);
	if (!memory || memory->prepare() != kIOReturnSuccess) {
		return nullptr;
	}
	bzero(memory->getBytesNoCopy(), size);
	for (uint32_t at = 0; at < size; at += 4096) {
		uint64_t physical = memory->getPhysicalSegment(at, nullptr, kIOMemoryMapperNone);
		if (!physical || (physical & 4095) || physical >= 0x8000000000ULL) {
			return nullptr;
		}
	}
	return memory;
}

static bool
blade_gpu_run(blade_gpu &gpu, const char *name, uint32_t base, int engine, uint32_t address, int test, const blade_gpu_screen *screen)
{
	uint32_t control = gpu.read(base + 0x3c), status = gpu.read(base + 0x234);
	blade_say("gpu %s before: ring %#x execlist %#x %#x mode %#x mi %#x status page %#x\n", name, control, status,
	    gpu.read(base + 0x238), gpu.read(base + 0x29c), gpu.read(base + 0x9c), gpu.read(base + 0x80));
	if (control & 1) {
		blade_say("gpu %s is in use: not touched\n", name);
		return false;
	}
	uint32_t picture = screen ? screen->pitch * screen->height : 0;
	IOBufferMemoryDescriptor *memory = blade_gpu_memory(GPU_PAGES * 4096, true), *tables = blade_gpu_memory(GPU_TABLES * 4096, true),
	    *target = picture ? blade_gpu_memory(round_page_32(picture), false) : nullptr;
	if (!memory || !tables || (picture && !target)) {
		blade_say("gpu %s: no memory\n", name);
		return false;
	}
	uint8_t *page = (uint8_t *)memory->getBytesNoCopy();
	uint64_t physical = memory->getPhysicalSegment(0, nullptr, kIOMemoryMapperNone);
	gpu_space space = {(uint64_t *)tables->getBytesNoCopy(), tables->getPhysicalSegment(0, nullptr, kIOMemoryMapperNone), GPU_TABLES, 0};
	bool mapped = true;
	for (uint32_t i = 3; i < 8; i++) {
		mapped &= gpu_map(&space, GPU_SPACE + i * 4096, physical + i * 4096);
	}
	for (uint32_t at = 0; at < picture; at += 4096) {
		uint64_t entry = *gpu.table(at);        // where the firmware's picture is, from the table the display uses
		mapped &= (entry & 1) && gpu_map(&space, GPU_PICTURE + at, entry & 0x7ffffff000ULL) &&
		    gpu_map(&space, GPU_TARGET + at, target->getPhysicalSegment(at, nullptr, kIOMemoryMapperNone));
	}
	if (!mapped) {
		blade_say("gpu %s: the address space could not be made\n", name);
		return false;
	}
	uint32_t *list = (uint32_t *)(page + 3 * 4096), used = 0;
	if (test == GPU_SQUARE) {
		used += gpu_fill(list, GPU_SPACE + 4 * 4096, GPU_SIDE * 4, 0, 0, GPU_SIDE, GPU_GREEN);
	} else if (test == GPU_SCREEN) {
		used += gpu_copy(list, GPU_TARGET, GPU_PICTURE, screen->pitch, screen->width, screen->height);
		used += gpu_fill(list + used, GPU_PICTURE, screen->pitch, 40, screen->height - 136, 96, GPU_GREEN);
	}
	list[used] = 0x0au << 23;                               // end of the list
	const uint32_t value = 0xb1ade000u | (uint32_t)engine << 4 | (uint32_t)test << 8;
	uint32_t tail = gpu_ring((uint32_t *)(page + 2 * 4096), address + 4096, value, GPU_SPACE + 3 * 4096, engine);
	gpu_context_image((uint32_t *)(page + 9 * 4096), base, space.physical, address + 2 * 4096, 4096, tail, engine);
	blade_gpu_flush(page, GPU_PAGES * 4096);
	blade_gpu_flush(space.table, GPU_TABLES * 4096);
	if (target) {
		blade_gpu_flush(target->getBytesNoCopy(), picture);
	}
	for (uint32_t i = 0; i < GPU_PAGES; i++) {
		*gpu.table(address + i * 4096) = (physical + i * 4096) | 1;
	}
	OSSynchronizeIO();
	uint64_t check = *gpu.table(address + (GPU_PAGES - 1) * 4096);
	gpu.write(0x101008, 1);                 // forget old translations
	(void)gpu.read(0x101008);
	if (check != ((physical + (GPU_PAGES - 1) * 4096) | 1)) {
		blade_say("gpu %s: the page table did not take an entry (%#llx)\n", name, check);
		return false;
	}
	gpu.write(0xcec4, 0);                   // forget an old fault
	GPU_STEP("%s: next, start the engine\n", name);
	gpu.write(base + 0x98, 0xffffffff);
	gpu.write(base + 0x29c, GPU_MASKED_ON(1u << 3));        // lists, not the old single ring
	gpu.write(base + 0x9c, GPU_MASKED_OFF(1u << 8));        // not stopped
	gpu.write(base + 0x80, address);
	(void)gpu.read(base + 0x80);
	GPU_STEP("%s: next, hand it the commands\n", name);
	static uint32_t runs;
	uint64_t descriptor = gpu_descriptor(address + 8 * 4096, engine, ++runs);
	gpu.write(base + 0x510, (uint32_t)descriptor);
	gpu.write(base + 0x514, (uint32_t)(descriptor >> 32));
	gpu.write(base + 0x518, 0);
	gpu.write(base + 0x51c, 0);
	uint64_t begin = mach_absolute_time(), nanoseconds = 0;
	gpu.write(base + 0x550, 1);

	volatile uint32_t *result = (volatile uint32_t *)(page + 4096);
	for (int i = 0; i < 100000 && result[1] != value + 1; i++) {
		IODelay(10);
		blade_gpu_flush(result, 64);
	}
	absolutetime_to_nanoseconds(mach_absolute_time() - begin, &nanoseconds);
	IOSleep(5);
	uint32_t right = 0, asked = 0;
	if (test == GPU_SQUARE) {
		blade_gpu_flush(page + 4 * 4096, GPU_SIDE * GPU_SIDE * 4);
		for (; asked < GPU_SIDE * GPU_SIDE; asked++) {
			right += ((uint32_t *)(page + 4 * 4096))[asked] == GPU_GREEN;
		}
	} else if (test == GPU_SCREEN) {
		// Every 64th pixel against the screen itself. The clock or the pointer may have changed a few since.
		const uint32_t *copy = (const uint32_t *)target->getBytesNoCopy();
		blade_gpu_flush((void *)(uintptr_t)copy, picture);
		for (uint32_t i = 0; i < picture / 4; i += 64, asked++) {
			right += copy[i] == screen->pixels[i];
		}
	}
	bool passed = result[0] == value && result[1] == value + 1 && right >= asked - asked / 20;
	blade_say("gpu %s %s: results %#x %#x, %u of %u pixels right, %llu us\n", name, passed ? "PASS" : "FAIL", result[0], result[1],
	    right, asked, nanoseconds / 1000);
	blade_say("gpu %s after: head %#x tail %#x ctl %#x at %#x ipeir %#x ipehr %#x eir %#x esr %#x execlist %#x %#x fault %#x %#x %#x\n",
	    name, gpu.read(base + 0x34), gpu.read(base + 0x30), gpu.read(base + 0x3c), gpu.read(base + 0x74),
	    gpu.read(base + 0x64), gpu.read(base + 0x68), gpu.read(base + 0xb0), gpu.read(base + 0xb8), gpu.read(base + 0x234),
	    gpu.read(base + 0x238), gpu.read(0xcec4), gpu.read(0xceb8), gpu.read(0xcebc));
	return passed;
}

static void
blade_gpu_thread(void *, wait_result_t)
{
	IOSleep(45000);
	OSDictionary *match = IOService::serviceMatching("IOPCIDevice");
	OSString *number = OSString::withCString(BLADE_GPU_MATCH);
	match->setObject("IOPCIMatch", number);
	number->release();
	OSIterator *found = IOService::getMatchingServices(match);
	IOService *pci = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr;
	IOMemoryMap *map = pci ? pci->mapDeviceMemoryWithIndex(0, kIOMapInhibitCache) : nullptr;
	blade_gpu gpu = {};
	do {
		if (!map || map->getLength() != 16u << 20) {
			blade_say("gpu: %s\n", !pci ? BLADE_GPU_NAME " NOT FOUND" : "its registers cannot be mapped");
			break;
		}
		gpu.regs = (volatile uint8_t *)map->getVirtualAddress();
		// The graphics' own IOMMU must not translate: its tables would not know our pages.
		IOMemoryDescriptor *unit = IOMemoryDescriptor::withAddressRange(0xfed90000, 4096, kIODirectionIn, nullptr);
		IOMemoryMap *remap = unit ? unit->map(kIOMapInhibitCache) : nullptr;
		uint32_t translating = remap ? *(volatile uint32_t *)(remap->getVirtualAddress() + 0x1c) : ~0u;
		OSSafeReleaseNULL(remap);
		OSSafeReleaseNULL(unit);
		GPU_STEP(BLADE_GPU_NAME " registers at %#llx, IOMMU status %#x; next, wake it\n", map->getPhysicalAddress(), translating);
		bool render = blade_gpu_wake(gpu, 0xa278, 0xd84), other = blade_gpu_wake(gpu, 0xa188, 0x130044);
		blade_say("gpu awake: render %d, copy %d\n", render, other);
		if (!render || !other || (translating >> 31)) {
			blade_say("gpu: stopped here, no command was sent\n");
			break;
		}
		blade_say("gpu units: slice %#x subslice %#x eu-off %#x; clock request %#x now %#x limits %#x; rc6 %#x; guc %#x\n",
		    gpu.read(0x9138), gpu.read(0x913c), gpu.read(0x9134), gpu.read(0xa008), gpu.read(0xa01c), gpu.read(0x145998),
		    gpu.read(0xa090), gpu.read(0xc000));
		bool clear = true;
		const uint32_t address = 0x60000000;            // 1.5 GB into the 4 GB table
		for (uint32_t pipe = 0; pipe < 4; pipe++) {
			uint32_t at = 0x70180 + pipe * 0x1000, surface = gpu.read(at + 0x1c) & ~4095u;
			uint32_t on = gpu.read(at), size = gpu.read(at + 0x10);
			blade_say("gpu screen %c: control %#x picture at %#x stride %#x size %#x\n", 'A' + pipe, on, surface,
			    gpu.read(at + 8), size);
			if ((on >> 31) && surface >= address - (256u << 20)) {
				clear = false;
			}
		}
		blade_say("gpu table: first %#llx, ours %#llx\n", *gpu.table(0), *gpu.table(address));
		if (!clear) {
			blade_say("gpu: the screen's picture is too near, stopped\n");
			break;
		}
		bool draw = blade_gpu_run(gpu, "render", 0x2000, GPU_RENDER, address + 0x100000, GPU_STORES, nullptr);
		IOSleep(3500);
		bool copy = blade_gpu_run(gpu, "copy", 0x22000, GPU_COPY, address, GPU_SQUARE, nullptr), shown = false;
		// The real screen: only the picture the firmware left, at the start of the table, in plain rows.
		uint32_t size = gpu.read(0x70190), on = gpu.read(0x70180);
		blade_gpu_screen screen = {(size & 0xffff) + 1, (size >> 16) + 1, gpu.read(0x70188) * 64, nullptr};
		IOMemoryMap *aperture = pci->mapDeviceMemoryWithIndex(1, kIOMapInhibitCache);
		if (copy && aperture && (on >> 31) && !(on >> 10 & 7) && !gpu.read(0x7019c) && screen.width == 2560 && screen.height == 1440 &&
		    screen.pitch == 2560 * 4 && aperture->getLength() >= screen.pitch * screen.height) {
			screen.pixels = (volatile uint32_t *)aperture->getVirtualAddress();
			IOSleep(3500);
			shown = blade_gpu_run(gpu, "screen", 0x22000, GPU_COPY, address + 0x200000, GPU_SCREEN, &screen);
			// The same at the chip's own highest clock: units of 50 MHz in the limits, a third of that in the request.
			uint32_t slow = gpu.read(0xa008), top = gpu.read(0x145998) & 0xff;
			uint32_t level = 0;
			PE_parse_boot_argn("blade-gpu-test", &level, sizeof(level));
			if (shown && level >= 2 && top >= 7 && top <= 40) {
				gpu.write(0xa008, (top * 3) << 23);
				IOSleep(100);
				blade_say("gpu clock: asked %u MHz, runs at %u MHz\n", top * 50, (gpu.read(0xa01c) >> 23) * 50 / 3);
				IOSleep(3500);
				blade_gpu_run(gpu, "fast screen", 0x22000, GPU_COPY, address + 0x300000, GPU_SCREEN, &screen);
				gpu.write(0xa008, slow);
			}
		}
		blade_say("gpu RESULT: render %s, copy %s, screen %s\n", draw ? "PASS" : "FAIL", copy ? "PASS" : "FAIL",
		    shown ? "PASS" : copy ? "FAIL" : "not tried");
	} while (false);
	if (gpu.regs) {                         // let it sleep again
		gpu.write(0xa188, GPU_MASKED_OFF(1));
		gpu.write(0xa278, GPU_MASKED_OFF(1));
		blade_say("gpu released\n");
	}
	OSSafeReleaseNULL(found);
	match->release();
	thread_terminate(current_thread());
}

extern "C" void
blade_gpu_test(void)
{
	uint32_t enabled = 0;
	thread_t thread;
	if (PE_parse_boot_argn("blade-gpu-test", &enabled, sizeof(enabled)) && enabled &&
	    kernel_thread_start(blade_gpu_thread, nullptr, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
}

/*
 * BladeGPU: lets programs use the Intel graphics through the calls Mesa's Vulkan driver makes (gpu/drm_core.h). Nothing is
 * touched until the first program opens it. One list runs at a time; a list that does not end in 8 seconds is reported, the
 * engine is reset and its queue refused from then on. boot-args: blade-gpu=0 leaves it out; blade-gpu-clock=N: the clock while
 * there is work, in MHz (1000; blade-video=0: no video decoder, 1: for programs that ask, 2: listed for all; 0 keeps the firmware's). 100 ms without work bring the firmware's clock back. Needs gpu_test.inc for the register access.
 */
#include <IOKit/IOUserClient.h>
#include <IOKit/IOLocks.h>
#include <kern/thread_call.h>
#include <sys/kauth.h>
#include "gpu/drm-uapi/drm.h"
#include "gpu/drm-uapi/xe_drm.h"
#include "gpu/engine.h"

struct gpu_facts { uint64_t memory, subslices, units; uint32_t device, revision, clock, video; };
struct gpu_pages { IOMemoryDescriptor *memory; uint8_t *at; uint64_t size; bool user; };
static IOLock *blade_gpu_mutex, *blade_gpu_wait_lock;
static int blade_gpu_event, blade_gpu_bell;
static blade_gpu blade_gpu_chip;
static gpu_facts blade_gpu_about;
static uint64_t blade_gpu_made, blade_gpu_made_bytes, blade_gpu_made_ns;        // for the log

static void gpu_lock(void) { IOLockLock(blade_gpu_mutex); }
static void gpu_unlock(void) { IOLockUnlock(blade_gpu_mutex); }
static void gpu_wake(void) { IOLockWakeup(blade_gpu_mutex, &blade_gpu_event, false); }
static void gpu_flush(void *at, size_t size) { blade_gpu_flush(at, size); }
static int gpu_in(void *to, uint64_t from, size_t size) { return copyin((user_addr_t)from, (caddr_t)to, size); }
static int gpu_out(const void *from, uint64_t to, size_t size) { return copyout(from, (user_addr_t)to, size); }
static void gpu_facts(struct gpu_facts *f) { *f = blade_gpu_about; }

static void *
gpu_alloc(size_t size)
{
	return IOMallocZeroData(size);
}

static void
gpu_free(void *at, size_t size)
{
	IOFreeData(at, size);
}

static uint64_t
gpu_now(void)
{
	uint64_t ns;
	absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
	return ns;
}

static int
gpu_sleep(int64_t ns)
{
	wait_result_t r;

	if (ns == INT64_MAX) {
		r = (wait_result_t)IOLockSleep(blade_gpu_mutex, &blade_gpu_event, THREAD_ABORTSAFE);
	} else {
		AbsoluteTime end;
		uint64_t span;
		nanoseconds_to_absolutetime(ns > 0 ? (uint64_t)ns : 0, &span);
		clock_absolutetime_interval_to_deadline(span, &end);
		r = (wait_result_t)IOLockSleepDeadline(blade_gpu_mutex, &blade_gpu_event, end, THREAD_ABORTSAFE);
	}
	return r == THREAD_AWAKENED ? 0 : r == THREAD_TIMED_OUT ? ETIME : EINTR;
}

static uint64_t *
gpu_table_page(uint64_t *physical)
{
	enum { AT_ONCE = 64 };
	static IOBufferMemoryDescriptor *block;         // never given back
	static uint32_t used = AT_ONCE;

	if (used == AT_ONCE) {
		block = blade_gpu_memory(AT_ONCE * 4096, false);
		if (!block) {
			return nullptr;
		}
		used = 0;
	}
	*physical = block->getPhysicalSegment(used * 4096, nullptr, kIOMemoryMapperNone);
	return (uint64_t *)((uint8_t *)block->getBytesNoCopy() + used++ * 4096);
}

static gpu_pages *
gpu_pages_make(uint64_t size)
{
	const uint64_t start = gpu_now();
	gpu_pages *p = (gpu_pages *)gpu_alloc(sizeof(*p));
	IOBufferMemoryDescriptor *memory = p ? IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task,
	    (IOOptionBits)kIODirectionInOut | kIOMemoryKernelUserShared, size, 4096) : nullptr;

	if (memory && memory->prepare() != kIOReturnSuccess) {
		memory->release();
		memory = nullptr;
	}
	if (!memory) {
		if (p) {
			gpu_free(p, sizeof(*p));
		}
		return nullptr;
	}
	p->memory = memory;
	p->at = (uint8_t *)memory->getBytesNoCopy();
	p->size = size;
	__atomic_add_fetch(&blade_gpu_made, 1, __ATOMIC_RELAXED);
	__atomic_add_fetch(&blade_gpu_made_bytes, size, __ATOMIC_RELAXED);
	__atomic_add_fetch(&blade_gpu_made_ns, gpu_now() - start, __ATOMIC_RELAXED);
	return p;                       // the memory comes zeroed
}

static gpu_pages *
gpu_pages_user(void *task, uint64_t at, uint64_t size)
{
	gpu_pages *p = (gpu_pages *)gpu_alloc(sizeof(*p));
	IOMemoryDescriptor *memory = p ? IOMemoryDescriptor::withAddressRange(at, size, kIODirectionInOut, (task_t)task) : nullptr;

	if (memory && memory->prepare() != kIOReturnSuccess) {
		memory->release();
		memory = nullptr;
	}
	if (!memory) {
		if (p) {
			gpu_free(p, sizeof(*p));
		}
		return nullptr;
	}
	p->memory = memory;
	p->size = size;
	p->user = true;
	return p;
}

static uint64_t
gpu_pages_physical(gpu_pages *p, uint64_t offset)
{
	return offset < p->size ? p->memory->getPhysicalSegment(offset, nullptr, kIOMemoryMapperNone) : 0;
}

static void
gpu_pages_free(gpu_pages *p)
{
	p->memory->complete();
	p->memory->release();
	gpu_free(p, sizeof(*p));
}

static void blade_gpu_hold(void);                // gpu_rest.inc
static void blade_gpu_let_go(void);

static void
gpu_cycles(uint64_t *cycles, uint64_t *cpu, uint64_t *delta)
{
	blade_gpu_hold();
	uint32_t high, low, again = blade_gpu_chip.read(GPU_BASE + 0x35c);

	do {
		high = again;
		*cpu = gpu_now();
		low = blade_gpu_chip.read(GPU_BASE + 0x358);
		*delta = gpu_now() - *cpu;
		again = blade_gpu_chip.read(GPU_BASE + 0x35c);
	} while (high != again);
	blade_gpu_let_go();
	*cycles = ((uint64_t)high << 32 | low) & 0xfffffffffull;
}

struct gpu_queue;
static int gpu_queue_make(gpu_queue *, uint64_t);
static void gpu_queue_free(gpu_queue *);
#include "gpu/drm_core.h"

/* ---- the engine ---- */

// Global addresses: a page for results, one for the engine's reports, then 256 KB for each queue: its context (a page of
// its own, then the registers and the 3D state) and its ring. Far behind the firmware's picture.
enum : uint32_t { GPU_WINDOW = 0x60000000, GPU_QUEUES = 512, GPU_STRIDE = 0x40000, GPU_CONTEXT_PAGES = 24, GPU_RING_PAGES = 4 };
struct blade_gpu_engine { gpu_pages *pages; uint32_t address, slot, tail; bool ran; };
static uint32_t blade_gpu_slots[GPU_QUEUES / 32];
static volatile uint32_t *blade_gpu_results, *blade_gpu_reports;
static uint32_t blade_gpu_early_depth, blade_gpu_hangs;
static volatile uint32_t *blade_gpu_video_reports;      // set once the video engine has been started
static uint32_t blade_gpu_video_hangs;
static bool blade_gpu_video_start(void);
static bool blade_gpu_up, blade_gpu_tried;

static void
blade_gpu_global(uint32_t address, gpu_pages *p)
{
	for (uint32_t at = 0; at < p->size; at += 4096) {
		*blade_gpu_chip.table(address + at) = gpu_pages_physical(p, at) | 1;
	}
	OSSynchronizeIO();
	(void)*blade_gpu_chip.table(address);
	blade_gpu_chip.write(0x101008, 1);              // forget old translations
	(void)blade_gpu_chip.read(0x101008);
}

static int
gpu_queue_make(gpu_queue *q, uint64_t top)
{
	uint32_t slot = 0;

	if (q->video) {
		blade_gpu_hold();
		const bool good = blade_gpu_video_start();
		blade_gpu_let_go();
		if (!good) {
			return ENODEV;
		}
	}
	while (slot < GPU_QUEUES && (blade_gpu_slots[slot / 32] >> (slot % 32) & 1)) {
		slot++;
	}
	blade_gpu_engine *e = slot < GPU_QUEUES ? (blade_gpu_engine *)gpu_alloc(sizeof(*e)) : nullptr;
	if (!e || !(e->pages = gpu_pages_make((GPU_CONTEXT_PAGES + GPU_RING_PAGES) * 4096))) {
		if (e) {
			gpu_free(e, sizeof(*e));
		}
		return ENOMEM;
	}
	blade_gpu_slots[slot / 32] |= 1u << (slot % 32);
	e->slot = slot;
	e->address = GPU_WINDOW + 0x100000 + slot * GPU_STRIDE;
	gpu_context_image((uint32_t *)(void *)(e->pages->at + 4096), q->video ? GPU_VIDEO_BASE : GPU_BASE, top, e->address + GPU_CONTEXT_PAGES * 4096,
	    GPU_RING_PAGES * 4096, 0, q->video ? GPU_VIDEO : GPU_RENDER);
	blade_gpu_flush(e->pages->at, e->pages->size);
	blade_gpu_global(e->address, e->pages);
	q->engine = e;
	return 0;
}

static void
gpu_queue_free(gpu_queue *q)
{
	blade_gpu_engine *e = (blade_gpu_engine *)q->engine;

	for (uint32_t at = 0; at < e->pages->size; at += 4096) {
		*blade_gpu_chip.table(e->address + at) = gpu_scratch[0].physical | 1;
	}
	OSSynchronizeIO();
	blade_gpu_slots[e->slot / 32] &= ~(1u << (e->slot % 32));
	gpu_pages_free(e->pages);
	gpu_free(e, sizeof(*e));
}

static void
blade_gpu_settings(void)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t last[64], own[32];

	for (const gpu_setting &s : gpu_settings) {
		g.write(s.at, s.clear == ~0u ? s.set : (g.read(s.at) & ~s.clear) | s.set);
	}
	gpu_cache_tables(last, own);
	for (int i = 0; i < 64; i++) {
		g.write(0x4000 + i * 4, last[i]);
	}
	for (int i = 0; i < 32; i++) {
		g.write(0xb020 + i * 4, own[i]);
	}
	g.write(0xcec4, 0);                             // forget an old fault
	g.write(GPU_BASE + 0x98, 0xffffffff);
	g.write(GPU_BASE + 0x29c, GPU_MASKED_ON(1u << 3));
	g.write(GPU_BASE + 0x9c, GPU_MASKED_OFF(1u << 8));
	g.write(GPU_BASE + 0x80, GPU_WINDOW + 4096);
	(void)g.read(GPU_BASE + 0x80);
}

// The video engine. Woken and set up when the first program asks for it, and left awake; nothing here touches the render engine.
static void
blade_gpu_video_settings(void)
{
	blade_gpu &g = blade_gpu_chip;

	for (const gpu_setting &s : gpu_video_settings) {
		const uint32_t at = GPU_VIDEO_BASE + s.at;
		g.write(at, s.clear == ~0u ? s.set : (g.read(at) & ~s.clear) | s.set);
	}
	for (uint32_t i = 0; i < 12; i++) {             // no further registers for a program's own list
		g.write(GPU_VIDEO_BASE + 0x4d0 + i * 4, GPU_VIDEO_BASE + 0x94);
	}
	g.write(GPU_VIDEO_BASE + 0x80, GPU_WINDOW + 2 * 4096);
	(void)g.read(GPU_VIDEO_BASE + 0x80);
}

static bool
blade_gpu_video_start(void)
{
	blade_gpu &g = blade_gpu_chip;
	static bool tried;

	if (tried || !blade_gpu_up) {
		return blade_gpu_video_reports != nullptr && blade_gpu_video_hangs < 3;
	}
	tried = true;
	const uint32_t off = g.read(GPU_VIDEO_FUSE);
	blade_say("blade-video: first use, boxes off %#x; next, wake it\n", off);
	if ((off & 1) || !blade_gpu_wake(g, GPU_VIDEO_WAKE, GPU_VIDEO_AWAKE)) {
		blade_say("blade-video: not there or does not wake, not used\n");
		return false;
	}
	if (g.read(GPU_VIDEO_BASE + 0x3c) & 1) {
		blade_say("blade-video: the engine is in use, not used\n");
		return false;
	}
	gpu_pages *own = gpu_pages_make(4096);          // kept
	if (!own) {
		return false;
	}
	blade_gpu_flush(own->at, own->size);
	blade_gpu_global(GPU_WINDOW + 2 * 4096, own);
	blade_gpu_video_settings();
	blade_gpu_video_reports = (volatile uint32_t *)(void *)own->at;
	blade_say("blade-video: ready, mode %#x status %#x scaler %#x\n", g.read(GPU_VIDEO_BASE + 0x29c), g.read(GPU_VIDEO_BASE + 0x80),
	    g.read(GPU_VIDEO_BASE + 0x890));
	return true;
}

#include "gpu_rest.inc"

// The clock: units of 50 MHz in the limits, a third of that in the request.
static uint32_t blade_gpu_slow, blade_gpu_fast;
static bool blade_gpu_hurry;

static uint32_t
blade_gpu_mhz(void)
{
	return (blade_gpu_chip.read(0xa01c) >> 23) * 50 / 3;
}

static void
blade_gpu_clock(bool fast)
{
	if (blade_gpu_fast && fast != blade_gpu_hurry) {
		blade_gpu_hurry = fast;
		blade_gpu_chip.write(0xa008, fast ? blade_gpu_fast : blade_gpu_slow);
	}
}

// For the pointer as a picture of the screen's own (next step): how the firmware left the screen. Reads only.
static void
blade_gpu_screens(void)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t count[4];

	blade_say("blade-screens: buffers %#x %#x power %#x %#x\n", g.read(0x45008), g.read(0x44fe8), g.read(0x45404), g.read(0x45400));
	for (uint32_t i = 0; i < 4; i++) {
		count[i] = g.read(0x70040 + i * 0x1000);
	}
	const uint64_t start = gpu_now();
	IOSleep(200);
	for (uint32_t i = 0; i < 4; i++) {
		const uint32_t at = 0x70000 + i * 0x1000, time = 0x60000 + i * 0x1000;
		const uint32_t frames = g.read(at + 0x40) - count[i];
		if (!(g.read(at + 0x180) >> 31) && !(g.read(at + 8) >> 31)) {
			continue;
		}
		blade_say("blade-screens: %u: %u frames in %llu us, pipe %#x size %#x total %#x %#x source %#x scale %#x\n", i, frames,
		    (gpu_now() - start) / 1000, g.read(at + 8), g.read(time), g.read(time + 4), g.read(time + 0xc), g.read(time + 0x1c), g.read(0x68180 + i * 0x800));
		blade_say("blade-screens: plane %#x stride %#x at %#x size %#x surface %#x buffer %#x marks", g.read(at + 0x180), g.read(at + 0x188),
		    g.read(at + 0x18c), g.read(at + 0x190), g.read(at + 0x19c), g.read(at + 0x27c));
		for (uint32_t w = 0x240; w <= 0x268; w += 4) {
			blade_say(" %x", g.read(at + w));
		}
		blade_say("\nblade-screens: pointer %#x base %#x at %#x small %#x buffer %#x marks", g.read(at + 0x80), g.read(at + 0x84),
		    g.read(at + 0x88), g.read(at + 0xa0), g.read(at + 0x17c));
		for (uint32_t w = 0x140; w <= 0x168; w += 4) {
			blade_say(" %x", g.read(at + w));
		}
		blade_say("\nblade-screens: other planes %#x %#x buffers %#x %#x\n", g.read(at + 0x280), g.read(at + 0x380), g.read(at + 0x37c), g.read(at + 0x47c));
	}
}

#ifdef BLADE_SURFACE
extern "C" unsigned int blade_idle_level;       // deep_idle.inc, in the Surface's kernel only
#endif

// Once, with the lock held. Logged before each step.
static bool
blade_gpu_start(void)
{
	blade_gpu &g = blade_gpu_chip;
	uint32_t asked = 1000;

	blade_gpu_slow = g.read(0xa008);

	blade_say("blade-gpu: first use; next, wake it\n");
	if (!blade_gpu_wake(g, 0xa278, 0xd84) || !blade_gpu_wake(g, 0xa188, 0x130044)) {
		blade_say("blade-gpu: it does not wake, not used\n");
		return false;
	}
	if (g.read(GPU_BASE + 0x3c) & 1) {
		blade_say("blade-gpu: the engine is in use, not used\n");
		return false;
	}
	for (uint32_t pipe = 0; pipe < 4; pipe++) {
		uint32_t at = 0x70180 + pipe * 0x1000;
		if ((g.read(at) >> 31) && (g.read(at + 0x1c) & ~4095u) >= GPU_WINDOW - (256u << 20)) {
			blade_say("blade-gpu: the screen's picture is too near, not used\n");
			return false;
		}
	}
	uint32_t fuse = g.read(0x9134) & 0xff, config = g.read(0xd00);
	static const uint32_t crystal[] = {24000000, 19200000, 38400000, 25000000};
	uint32_t gpu_mem_mb = 6144;
	PE_parse_boot_argn("blade-gpu-mem-mb", &gpu_mem_mb, sizeof(gpu_mem_mb));
	uint64_t mem_cap = (uint64_t)gpu_mem_mb << 20;
	if (mem_cap < (512ULL << 20) || mem_cap > max_mem / 2 - GPU_FOR_SCREEN) {        // with the desktop's share never over half
		mem_cap = max_mem / 2 - GPU_FOR_SCREEN;
	}
	blade_gpu_about.memory = mem_cap;
	blade_gpu_about.device = BLADE_GPU_ID;
	blade_gpu_about.revision = 1;
	blade_gpu_about.video = 1;
	PE_parse_boot_argn("blade-video", &blade_gpu_about.video, sizeof(blade_gpu_about.video));
	blade_gpu_about.subslices = g.read(0x913c) & 0x3f;
	for (int i = 0; i < 8; i++) {                   // one bit of the fuse is two units, set when they are off
		blade_gpu_about.units |= fuse >> i & 1 ? 0 : 3ull << (2 * i);
	}
	blade_gpu_about.clock = crystal[config >> 3 & 3] >> (3 - (config >> 1 & 3));
	gpu_pages *own = gpu_pages_make(2 * 4096);
	if (!own || !gpu_scratch_make()) {
		blade_say("blade-gpu: no memory\n");
		return false;
	}
	blade_gpu_flush(own->at, own->size);
	blade_gpu_global(GPU_WINDOW, own);
	blade_gpu_results = (volatile uint32_t *)(void *)own->at;
	blade_gpu_reports = (volatile uint32_t *)(void *)(own->at + 4096);
	blade_gpu_early_depth = g.read(0x5584);
	blade_say("blade-gpu: subslices %#llx units %#llx time %u Hz (%#x) steering %#x reg 5584 %#x; next, its settings\n",
	    blade_gpu_about.subslices, blade_gpu_about.units, blade_gpu_about.clock, config, g.read(0xfdc), blade_gpu_early_depth);
	blade_gpu_settings();
	const uint32_t max_mhz = (g.read(0x145998) & 0xff) * 50;
	PE_parse_boot_argn("blade-gpu-clock", &asked, sizeof(asked));
	if (asked >= 200 && asked <= max_mhz) {
		blade_gpu_fast = (asked * 3 / 50) << 23;
	}
	blade_say("blade-gpu: ready, clock request %#x, with work %#x (max %u MHz, mem %llu MB), runs at %u MHz, caches %#x %#x, mode %#x\n",
	    blade_gpu_slow, blade_gpu_fast, max_mhz, blade_gpu_about.memory >> 20, blade_gpu_mhz(), g.read(0x4008), g.read(0xb024), g.read(GPU_BASE + 0x29c));
	// Both kinds of rest by themselves (tools/trial_stage.py gives the boot arguments). Here and not earlier: the start-up is over by then,
	// and a chip that misbehaves shows it with the desktop's driver loaded. debug.blade_idle and debug.blade_gpu_rest still change them.
	uint32_t rest = 0;
	if (PE_parse_boot_argn("blade-gpu-rest", &rest, sizeof(rest)) && rest <= 2) {
		blade_rest_asked = rest;                // the worker follows at its next turn
	}
#ifdef BLADE_SURFACE
	uint32_t deep = 0;
	if (PE_parse_boot_argn("blade-idle", &deep, sizeof(deep)) && deep <= 4) {
		blade_idle_level = deep;
	}
	blade_say("blade-gpu: rest at the start: processor %u, graphics %u\n", blade_idle_level, blade_rest_asked);
#endif
	return true;
}

static void
blade_gpu_tell(const char *what, const gpu_job *job)
{
	blade_gpu &g = blade_gpu_chip;
	const bool video = job->queue->video;
	const uint32_t b = video ? GPU_VIDEO_BASE : GPU_BASE;
	const volatile uint32_t *reports = video ? blade_gpu_video_reports : blade_gpu_reports;

	blade_say("blade-gpu: %s: %slist %llu at %#llx\n", what, video ? "VIDEO " : "", job->fence, job->address);
	blade_say("blade-gpu: head %#x tail %#x ctl %#x at %#x %08x ipeir %#x ipehr %#x eir %#x instdone %#x execlist %#x %#x fault %#x %#x %#x\n",
	    g.read(b + 0x34), g.read(b + 0x30), g.read(b + 0x3c), g.read(b + 0x5c), g.read(b + 0x74), g.read(b + 0x64), g.read(b + 0x68),
	    g.read(b + 0xb0), g.read(b + 0x6c), g.read(b + 0x234), g.read(b + 0x238), g.read(0xcec4), g.read(0xceb8), g.read(0xcebc));
	blade_say("blade-gpu: batch %#x %08x seen %u %u reports", g.read(b + 0x168), g.read(b + 0x140), blade_gpu_results[0], blade_gpu_results[1]);
	for (int i = 0x10; i < 0x30; i += 4) {
		blade_say(" %x %x %x %x", reports[i], reports[i + 1], reports[i + 2], reports[i + 3]);
	}
	blade_say("\n");
}

static void
blade_gpu_reset(bool video)
{
	blade_gpu &g = blade_gpu_chip;
	const uint32_t base = video ? GPU_VIDEO_BASE : GPU_BASE;
	uint32_t which = video ? GPU_VIDEO_RESET : 1u << 1;     // the one engine alone
	int ready = 0, done = 0;
	bool scaler = false;

	g.write(base + 0xd0, GPU_MASKED_ON(1));         // may I?
	for (; ready < 1000 && !(g.read(base + 0xd0) & 2); ready++) {
		IODelay(10);
	}
	if (video && (g.read(base + 0x890) & 1)) {      // it holds the scaler: both or neither
		scaler = true;
		g.write(base + 0x88c, g.read(base + 0x88c) | 1);
		for (int i = 0; i < 100 && !(g.read(base + 0x890) & 2); i++) {
			IODelay(10);
		}
		which |= g.read(base + 0x890) & 1 ? GPU_SCALER_RESET : 0;
	}
	g.write(0x941c, which);
	for (; done < 5000 && (g.read(0x941c) & which); done++) {
		IODelay(10);
	}
	if (scaler) {
		g.write(base + 0x88c, g.read(base + 0x88c) & ~1u);
	}
	g.write(base + 0xd0, GPU_MASKED_OFF(1));
	blade_say("blade-gpu: %sengine reset, asked %d, took %d\n", video ? "VIDEO " : "", ready * 10, done * 10);
	if (video) {
		blade_gpu_video_settings();
	} else {
		blade_gpu_settings();
	}
}

static uint32_t
blade_gpu_report(const volatile uint32_t *reports, uint32_t at)
{
	blade_gpu_flush((void *)(uintptr_t)(reports + at), 4);
	return reports[at];
}

// Runs one list to its end. No lock. False: it hung.
static bool
blade_gpu_job(const gpu_job *job)
{
	blade_gpu &g = blade_gpu_chip;
	blade_gpu_engine *e = (blade_gpu_engine *)job->queue->engine;
	uint32_t *ring = (uint32_t *)(void *)(e->pages->at + GPU_CONTEXT_PAGES * 4096);
	uint32_t *image = (uint32_t *)(void *)(e->pages->at + 4096);
	const bool video = job->queue->video;
	const uint32_t base = video ? GPU_VIDEO_BASE : GPU_BASE;
	const volatile uint32_t *reports = video ? blade_gpu_video_reports : blade_gpu_reports;
	const uint32_t size = GPU_RING_PAGES * 4096, before = blade_gpu_report(reports, 0x2f);
	static uint32_t runs;
	static bool told;

	if (e->tail + GPU_RUN_MOST * 4 > size) {
		bzero((uint8_t *)ring + e->tail, size - e->tail);       // nothing to do up to the end
		blade_gpu_flush((uint8_t *)ring + e->tail, size - e->tail);
		e->tail = 0;
	}
	uint32_t words = video ? gpu_run_video(ring + e->tail / 4, job->address, GPU_WINDOW, job->fence) :
	    gpu_run(ring + e->tail / 4, job->address, GPU_WINDOW, job->fence, !e->ran, blade_gpu_early_depth);
	blade_gpu_flush((uint8_t *)ring + e->tail, words * 4);
	e->tail = (e->tail + words * 4) % size;
	image[CTX_TAIL] = e->tail;
	image[CTX_CONTROL] = GPU_MASKED_ON(1u << 3) | (e->ran ? GPU_MASKED_OFF(1) : GPU_MASKED_ON(1));
	blade_gpu_flush(image, 4096);
	OSSynchronizeIO();

	uint64_t descriptor = gpu_descriptor(e->address, video ? GPU_VIDEO : GPU_RENDER, (++runs & 0x3ff) + 1);
	g.write(base + 0x510, (uint32_t)descriptor);
	g.write(base + 0x514, (uint32_t)(descriptor >> 32));
	g.write(base + 0x518, 0);
	g.write(base + 0x51c, 0);
	g.write(base + 0x550, 1);

	const uint64_t start = gpu_now();
	volatile uint64_t *seen = (volatile uint64_t *)(volatile void *)blade_gpu_results;
	for (;;) {
		blade_gpu_flush((void *)(uintptr_t)seen, 8);
		if (*seen == job->fence) {
			break;
		}
		uint64_t spent = gpu_now() - start;
		if (spent > (video ? 2000000000ull : 8000000000ull)) {  // the desktop waits meanwhile
			return false;
		}
		if (spent < 250000) {
			IODelay(5);
		} else {
			IOLockLock(blade_gpu_wait_lock);
			AbsoluteTime end;
			clock_interval_to_deadline(spent < 5000000 ? 25 : spent < 20000000 ? 50 : 500, NSEC_PER_USEC, &end);
			(void)IOLockSleepDeadline(blade_gpu_wait_lock, &blade_gpu_bell, end, THREAD_UNINT);
			IOLockUnlock(blade_gpu_wait_lock);
		}
	}
	// The context is ours again only when the engine reports that it went idle: it still writes the registers back.
	uint32_t idle = 0, at = 0;
	for (; idle < 1000; idle++) {
		at = blade_gpu_report(reports, 0x2f);
		if (at != before && at < 12 && (blade_gpu_report(reports, 0x10 + at * 2) >> 15 & 0x7ff) == 0x7ff) {
			break;
		}
		IODelay(2);
	}
	e->ran = true;
	static uint32_t videos;
	if (video && videos < 8) {
		videos++;
		blade_say("blade-video: list %llu finished in %llu us, idle after %u us, report %u to %u\n", job->fence, (gpu_now() - start) / 1000, idle * 2, before, at);
	}
	if (idle == 1000 && !told) {
		told = true;
		blade_gpu_tell("no word that it went idle", job);
	}
	if (job->fence <= 8) {
		blade_say("blade-gpu: list %llu finished in %llu us, idle after %u us, report %u to %u\n", job->fence, (gpu_now() - start) / 1000,
		    idle * 2, before, at);
	}
	return true;
}

extern "C" int proc_selfpid(void);
extern "C" void proc_name(int pid, char *buf, int size);
static gpu_client *blade_gpu_clients;           // all open ones, under the lock

// Once a minute: the programs that hold the most, and what no program has a handle to any more (still bound, or waiting for the engine).
static void
blade_gpu_holders(void)
{
	enum { MOST = 8 };
	struct { int pid; uint64_t held; } top[MOST] = {};
	uint64_t held = 0;
	uint32_t open = 0;

	gpu_lock();
	const uint64_t all = gpu_total;
	for (gpu_client *c = blade_gpu_clients; c; c = c->next) {
		uint32_t at = MOST;
		held += c->held;
		open++;
		while (at > 0 && c->held > top[at - 1].held) {
			at--;
		}
		if (at < MOST) {
			memmove(&top[at + 1], &top[at], (MOST - at - 1) * sizeof(top[0]));
			top[at].pid = c->pid;
			top[at].held = c->held;
		}
	}
	gpu_unlock();
	blade_say("blade-gpu-holds: %u connections, %llu MB with a handle, %llu MB without, limit %llu MB\n", open, held >> 20,
	    (all > held ? all - held : 0) >> 20, blade_gpu_about.memory >> 20);
	for (uint32_t i = 0; i < MOST && top[i].held; i++) {
		char name[33] = {};
		proc_name(top[i].pid, name, sizeof(name));
		blade_say("blade-gpu-holds: %llu MB %s (%d)\n", top[i].held >> 20, name, top[i].pid);
	}
}

// A program was refused memory: say which, and who holds it all. At most once a second.
static void
blade_gpu_refusals(uint64_t now)
{
	static uint32_t told;
	static uint64_t when;
	char name[33] = {};

	gpu_lock();
	const auto r = gpu_refused;
	gpu_unlock();
	if (r.count == told || now - when < 1000000000ull) {
		return;
	}
	proc_name(r.pid, name, sizeof(name));
	blade_say("blade-gpu-refused: %u times, last %s (%d) asked %llu MB with %llu MB held; the desktop holds %llu MB\n", r.count - told, name, r.pid,
	    r.size >> 20, r.held >> 20, gpu_screen_total >> 20);
	told = r.count;
	when = now;
	blade_gpu_holders();
}

static uint64_t blade_gpu_worked;               // ns with work on the chip since the start, for debug.blade_gpu_use

static void
blade_gpu_worker(void *, wait_result_t)
{
	uint32_t reports = 0;
	gpu_job job;
	uint64_t since = 0, busy = 0, longest = 0, last = 0;
	uint32_t lists = 0;
	bool holding = true;                            // the graphics part is kept awake: blade_rest_holds starts at 1 for this

	gpu_lock();
	for (;;) {
		if (!gpu_next(&job)) {
			if (blade_gpu_up && (blade_rest_asked != 0) != blade_rest_on) {
				if (!holding) {
					blade_gpu_hold();
					holding = true;
				}
				blade_rest_follow();
			}
			const bool nap = holding && blade_rest_on;      // 20 ms without work: two pictures at 120 a second and a bit
			if (!blade_gpu_hurry && !nap) {
				(void)IOLockSleep(blade_gpu_mutex, &blade_gpu_event, THREAD_UNINT);
				continue;
			}
			const uint64_t quiet = gpu_now() - last, enough = nap ? 20 * NSEC_PER_MSEC : 500 * NSEC_PER_MSEC;
			if (quiet < enough) {
				AbsoluteTime end;
				clock_interval_to_deadline((uint32_t)((enough - quiet) / 1000 + 1), NSEC_PER_USEC, &end);
				(void)IOLockSleepDeadline(blade_gpu_mutex, &blade_gpu_event, end, THREAD_UNINT);
				continue;
			}
			blade_gpu_clock(false);
			if (nap) {
				blade_gpu_let_go();
				holding = false;
			}
			continue;
		}
		const bool video = job.queue->video;
		bool refuse = job.queue->banned || (video ? blade_gpu_video_hangs >= 3 : blade_gpu_hangs >= 8);
		gpu_unlock();
		if (job.fence == 1) {
			blade_say("blade-gpu: next, the first list\n");
		}
		if (!holding) {
			blade_gpu_hold();
			holding = true;
		}
		blade_gpu_clock(true);
		const uint64_t start = gpu_now();
		bool good = !refuse && blade_gpu_job(&job);
		const uint64_t end = gpu_now(), took = end - start;
		last = end;
		busy += took;
		__atomic_fetch_add(&blade_gpu_worked, took, __ATOMIC_RELAXED);
		longest = took > longest ? took : longest;
		lists++;
		blade_gpu_refusals(end);
		if (end - since > 10000000000ull) {
			blade_say("blade-gpu: %u lists in %llu ms, busy %llu ms, longest %llu us, now at %u MHz\n", lists,
			    since ? (end - since) / 1000000 : 0, busy / 1000000, longest / 1000, blade_gpu_mhz());
			blade_say("blade-gpu: meanwhile %llu memories made, %llu MB, %llu ms, live %llu MB (user %llu MB)\n", __atomic_exchange_n(&blade_gpu_made, 0, __ATOMIC_RELAXED),
			    __atomic_exchange_n(&blade_gpu_made_bytes, 0, __ATOMIC_RELAXED) >> 20, __atomic_exchange_n(&blade_gpu_made_ns, 0, __ATOMIC_RELAXED) / 1000000,
			    gpu_total >> 20, gpu_user_total >> 20);
			if (reports++ % 6 == 0) {
				blade_gpu_holders();
			}
			since = end;
			busy = longest = lists = 0;
		}
		if (!good && !refuse) {
			(video ? blade_gpu_video_hangs : blade_gpu_hangs)++;
			blade_gpu_tell("HUNG", &job);
			blade_gpu_reset(video);
			((blade_gpu_engine *)job.queue->engine)->ran = true;
		}
		gpu_lock();
		gpu_finish(&job, !good);
	}
}

// For rootprobe/idle_sysctl.c.
extern "C" void blade_gpu_rest_ask(unsigned int level);
extern "C" void
blade_gpu_rest_ask(unsigned int level)
{
	if (blade_gpu_up && blade_gpu_mutex) {
		IOLockLock(blade_gpu_mutex);
		blade_rest_asked = level;
		IOLockWakeup(blade_gpu_mutex, &blade_gpu_event, false);
		IOLockUnlock(blade_gpu_mutex);
	}
}

// Reads no register, so it never wakes the graphics part.
extern "C" void blade_gpu_use_look(uint64_t out[4]);
extern "C" void
blade_gpu_use_look(uint64_t out[4])
{
	out[0] = __atomic_load_n(&blade_gpu_worked, __ATOMIC_RELAXED);
	out[1] = gpu_now();
	out[2] = gpu_total;
	out[3] = 0;
}

extern "C" void blade_gpu_rest_look(uint64_t out[8]);
extern "C" void
blade_gpu_rest_look(uint64_t out[8])
{
	const bool up = blade_gpu_up && blade_gpu_chip.regs;
	out[0] = blade_rest_asked;
	out[1] = blade_rest_on;
	out[2] = up ? blade_gpu_chip.read(REST_COUNT) : 0;      // needs no wake; in 1.28 microseconds
	out[3] = up ? blade_gpu_chip.read(REST_NOW) : 0;
	out[4] = blade_rest_naps;
	out[5] = blade_rest_losses;
	out[6] = blade_rest_longest / 1000;
	out[7] = blade_gpu_hangs + blade_gpu_video_hangs;
}

/* ---- IOKit ---- */

extern "C" void blade_screen_home(void);
extern "C" void blade_frame_shown(void);
struct blade_flip_calls;
enum { BLADE_FLIP_CALLS = 7 };                  // flip.inc checks it against the structure: one too few wrote over the stack (28 Dec 2026)
static bool blade_flip_start(blade_flip_calls *calls);

class BladeGPU : public IOService
{
	OSDeclareDefaultStructors(BladeGPU);
public:
	// The kernel crashed: its text goes to the firmware's picture.
	virtual IOReturn callPlatformFunction(const OSSymbol *name, bool wait, void *a, void *b, void *c, void *d) APPLE_KEXT_OVERRIDE
	{
		if (name == gIOPlatformPanicActionKey) {
			blade_screen_home();
			return kIOReturnSuccess;
		}
		return IOService::callPlatformFunction(name, wait, a, b, c, d);
	}
	using IOService::callPlatformFunction;
};
OSDefineMetaClassAndStructors(BladeGPU, IOService);
extern "C" bool blade_is_gpu_service(void *object);                          // for the one exception in darwin27/safari_gpu.inc
extern "C" bool blade_is_gpu_service(void *object) { return OSDynamicCast(BladeGPU, (OSObject *)object) != nullptr; }
static BladeGPU *blade_gpu_service;

// Named as Apple's: sandboxes let programs that draw open a user client of this name on an IOAccelerator (metal/kext).
class AGXDeviceUserClient : public IOUserClient
{
	OSDeclareDefaultStructors(AGXDeviceUserClient);
	gpu_client *fClient;
public:
	virtual bool initWithTask(task_t task, void *security, UInt32 type, OSDictionary *properties) APPLE_KEXT_OVERRIDE;
	virtual bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
	virtual IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
	virtual void stop(IOService *provider) APPLE_KEXT_OVERRIDE;
	virtual void free(void) APPLE_KEXT_OVERRIDE;
	virtual IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments *a, IOExternalMethodDispatch *, OSObject *, void *) APPLE_KEXT_OVERRIDE;
	virtual IOReturn clientMemoryForType(UInt32 type, IOOptionBits *options, IOMemoryDescriptor **memory) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(AGXDeviceUserClient, IOUserClient);

bool
AGXDeviceUserClient::initWithTask(task_t task, void *security, UInt32 type, OSDictionary *properties)
{
	if ((type != 0 && type != 0x584e4452) || !IOUserClient::initWithTask(task, security, type, properties)) {
		return false;
	}
	fClient = (gpu_client *)gpu_alloc(sizeof(*fClient));
	if (!fClient) {
		return false;
	}
	fClient->task = task;
	fClient->pid = proc_selfpid();
	char name[33] = {};
	proc_name(fClient->pid, name, sizeof(name));
	fClient->screen = kauth_getuid() == 88 && !strcmp(name, "WindowServer");        // 88: _windowserver
	// Our own lock: a thread that waits for the engine must not keep the others out.
	setProperty(kIOUserClientDefaultLockingKey, kOSBooleanFalse);
	setProperty(kIOUserClientDefaultLockingSetPropertiesKey, kOSBooleanFalse);
	setProperty(kIOUserClientDefaultLockingSingleThreadExternalMethodKey, kOSBooleanFalse);
	setProperty(kIOUserClientEntitlementsKey, kOSBooleanFalse);
	return true;
}

bool
AGXDeviceUserClient::start(IOService *provider)
{
	if (!IOUserClient::start(provider)) {
		return false;
	}
	gpu_lock();
	if (!blade_gpu_tried) {
		blade_gpu_tried = true;
		blade_gpu_up = blade_gpu_start();
	}
	bool up = blade_gpu_up;
	if (up) {
		fClient->next = blade_gpu_clients;
		blade_gpu_clients = fClient;
	}
	gpu_unlock();
	if (!up) {
		IOUserClient::stop(provider);
	}
	return up;
}

IOReturn
AGXDeviceUserClient::clientClose(void)
{
	terminate();
	return kIOReturnSuccess;
}

void
AGXDeviceUserClient::stop(IOService *provider)
{
	gpu_lock();
	fClient->closed = true;
	gpu_unlock();
	gpu_client_end(fClient);
	IOUserClient::stop(provider);
}

// Only now can no call be inside.
void
AGXDeviceUserClient::free(void)
{
	if (fClient) {
		gpu_client_end(fClient);
		gpu_lock();
		for (gpu_client **at = &blade_gpu_clients; *at; at = &(*at)->next) {
			if (*at == fClient) {
				*at = fClient->next;
				break;
			}
		}
		gpu_unlock();
		gpu_free(fClient, sizeof(*fClient));
	}
	IOUserClient::free();
}

// What Metal looks for, below BladeGPU: metal/kext matches its name. Once.
static IOReturn
blade_metal_publish(void)
{
	static uint32_t once;
	if (__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
		return kIOReturnSuccess;
	}
	IOService *nub = new IOService;
	if (!nub || !nub->init()) {
		OSSafeReleaseNULL(nub);
		return kIOReturnNoMemory;
	}
	nub->setName("blade-metal");
	static const char model[] = BLADE_GPU_MODEL;
	void (*const say)(const char *, ...) = blade_say;
	nub->setProperty("model", (void *)(uintptr_t)model, sizeof(model));
	nub->setProperty("BladeSay", (void *)(uintptr_t)&say, sizeof(say));     // metal/kext takes it away again
	void *flip[BLADE_FLIP_CALLS] = {nullptr, nullptr, (void *)(uintptr_t)blade_frame_shown};
	(void)blade_flip_start((blade_flip_calls *)(void *)flip);
	nub->setProperty("BladeFlip", (void *)flip, sizeof(flip));
	IOReturn r = nub->attach(blade_gpu_service) ? kIOReturnSuccess : kIOReturnError;
	if (r == kIOReturnSuccess) {
		nub->registerService(kIOServiceSynchronous);
	}
	nub->release();
	blade_say("blade-metal: offered to macOS (0x%x)\n", r);
	return r;
}

/*
 * 0: a call of drm_core.h, (number, the caller's structure); the answer is an errno. 1: a line for the boot log. 2: offer Metal
 * (root only). 3: what the Metal plugin found out about the device, once, from root or WindowServer's user (88); later programs
 * read it from the registry.
 */
IOReturn
AGXDeviceUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments *a, IOExternalMethodDispatch *, OSObject *, void *)
{
	if (selector == 0 && a->scalarInputCount == 2 && a->scalarOutputCount == 1 && current_task() == (task_t)fClient->task) {
		a->scalarOutput[0] = (uint64_t)(uint32_t)gpu_call(fClient, (uint32_t)a->scalarInput[0], a->scalarInput[1]);
		return kIOReturnSuccess;
	}
	if (selector == 1 && a->structureInput && a->structureInputSize > 0 && a->structureInputSize <= 400) {
		char line[401];
		memcpy(line, a->structureInput, a->structureInputSize);
		line[a->structureInputSize] = 0;
		for (char *c = line; *c; c++) {
			*c = *c < ' ' || *c > '~' ? '?' : *c;
		}
		blade_say("blade-gpu says: %s\n", line);
		return kIOReturnSuccess;
	}
	if (selector == 2) {
		return kauth_cred_issuser(kauth_cred_get()) ? blade_metal_publish() : kIOReturnNotPrivileged;
	}
	if (selector == 3 && a->structureInput && a->structureInputSize > 0 && a->structureInputSize <= 4096) {
		const uid_t who = kauth_getuid();
		IOService *on = getProvider();
		if (who != 0 && who != 88) {
			return kIOReturnNotPrivileged;
		}
		OSObject *have = on->copyProperty("XnuMetalCaps");
		if (!have) {
			on->setProperty("XnuMetalCaps", (void *)a->structureInput, a->structureInputSize);
		}
		OSSafeReleaseNULL(have);
		return kIOReturnSuccess;
	}
	return selector <= 3 ? kIOReturnBadArgument : kIOReturnUnsupported;
}

IOReturn
AGXDeviceUserClient::clientMemoryForType(UInt32 type, IOOptionBits *options, IOMemoryDescriptor **memory)
{
	IOReturn result = kIOReturnNotFound;

	gpu_lock();
	gpu_object *o = (gpu_object *)gpu_find(fClient, type, GPU_OBJECT);
	if (o && !o->pages->user) {
		o->pages->memory->retain();
		*memory = o->pages->memory;
		*options = 0;
		result = kIOReturnSuccess;
	}
	gpu_unlock();
	return result;
}

// With `metal`, the engine is started and Metal offered at once. True: both worked.
extern "C" bool blade_gpu_publish(bool metal);
extern "C" bool
blade_gpu_publish(bool metal)
{
	uint32_t wanted = metal;
	bool offered = false;
	thread_t thread;

	if (metal) {
		PE_parse_boot_argn("blade-gpu", &wanted, sizeof(wanted));
	}
	OSDictionary *match = wanted ? IOService::serviceMatching("IOPCIDevice") : nullptr;
	OSString *number = OSString::withCString(BLADE_GPU_MATCH);
	if (match) {
		match->setObject("IOPCIMatch", number);
	}
	number->release();
	OSIterator *found = match ? IOService::getMatchingServices(match) : nullptr;
	IOService *pci = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr;
	IOMemoryMap *map = pci ? pci->mapDeviceMemoryWithIndex(0, kIOMapInhibitCache) : nullptr;       // kept
	BladeGPU *service = map && map->getLength() == 16u << 20 ? new BladeGPU : nullptr;

	if (service && service->init() && service->attach(pci)) {
		blade_gpu_service = service;    // kept
		// System Information names the graphics, and asks Metal about them, only when the chip's own entry has a model
		static const char model[] = BLADE_GPU_MODEL;
		pci->setProperty("model", (void *)(uintptr_t)model, sizeof(model));
		service->retain();
		blade_gpu_chip.regs = (volatile uint8_t *)map->getVirtualAddress();
		blade_gpu_mutex = IOLockAlloc();
		blade_gpu_wait_lock = IOLockAlloc();
		blade_rest_lock = IOLockAlloc();
		service->setProperty("IOUserClientClass", "AGXDeviceUserClient");
		service->setProperty("IOPlatformPanicAction", 1ull, 32);
		if (blade_gpu_mutex && blade_gpu_wait_lock && blade_rest_lock && kernel_thread_start(blade_gpu_worker, nullptr, &thread) == KERN_SUCCESS) {
			thread_deallocate(thread);
			service->registerService();
			blade_say("blade-gpu: service ready\n");
			gpu_lock();
			blade_gpu_tried = true;
			offered = blade_gpu_up = blade_gpu_start();
			gpu_unlock();
			char word[8];
			if (offered && PE_parse_boot_argn("-v", word, sizeof(word))) {       // a report for the log that takes 0.2 s: Diagnose Mode only
				blade_gpu_screens();
			}
			offered = offered && blade_metal_publish() == kIOReturnSuccess;
		}
	} else if (wanted) {
		blade_say("blade-gpu: no " BLADE_GPU_NAME " here\n");
	}
	OSSafeReleaseNULL(service);
	OSSafeReleaseNULL(found);
	OSSafeReleaseNULL(match);
	return offered;
}

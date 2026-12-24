// thunder/kext/light.inc and outside.inc, as they are, against a pretend graphics chip: two monitors on, off, unplugged. tests/test_two_monitors.py.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <map>
#include <set>
#include <initializer_list>
typedef int IOReturn; typedef int wait_result_t; typedef uint32_t IOOptionBits; typedef uint32_t UInt32; typedef size_t IOByteCount;
enum { kIOReturnSuccess, kIOReturnBusy, kIOReturnNotFound, kIOReturnNoDevice, kIOReturnUnsupported, kIOReturnNoBandwidth, kIOReturnNoMemory, kIOReturnTimeout,
	kIOReturnNotReady, kIOReturnError, kIOMapInhibitCache = 0, kIODirectionInOut = 0, kIOMapWriteCombineCache = 0, kIOMemoryMapperNone = 0, THREAD_UNINT = 0 };
#define CHECK(x) do { if (!(x)) { printf("WRONG line %d: %s\n", __LINE__, #x); wrong++; } } while (0)
static int wrong;
static uint32_t *chip;                                  // 16 MB
static uint32_t hot = 3, speeds[4] = {0x14, 0x14, 0x14, 0x14};
static bool late;                                       // the chip has not turned yet
static std::set<uint32_t> written;
static std::map<uint32_t, uint32_t> tells;              // port -> how often it was spoken to
static uint64_t next_page = 0x100000000ULL;
struct IOMemoryMap { uint64_t getVirtualAddress() { return (uint64_t)chip; } uint64_t getLength() { return 16u << 20; } void release() {} };
struct IODeviceMemory { uint64_t getLength() { return 256u << 20; } };
static IOMemoryMap whole; static IODeviceMemory far_memory;
struct IOService; struct OSDictionary { void setObject(const char *, void *) {} void release() {} };
struct OSString { static OSString *withCString(const char *) { static OSString s; return &s; } void release() {} };
struct IOService { IOMemoryMap *mapDeviceMemoryWithIndex(int, int) { return &whole; } void retain() {} void release() {}
	uint32_t extendedConfigRead32(int at) { return at == 0x18 ? 0xc : 0x60; } IODeviceMemory *getDeviceMemoryWithRegister(int) { return &far_memory; }
	static OSDictionary *serviceMatching(const char *) { static OSDictionary d; return &d; } static struct OSIterator *getMatchingServices(OSDictionary *); };
typedef IOService IOPCIDevice; static IOService graphics;
struct OSIterator { IOService *getNextObject() { return &graphics; } void release() {} }; static OSIterator one;
OSIterator *IOService::getMatchingServices(OSDictionary *) { return &one; }
#define OSDynamicCast(type, x) (x)
#define OSSafeReleaseNULL(x) do { x = nullptr; } while (0)
static int kernel_task;
struct IOBufferMemoryDescriptor { uint8_t *at; uint64_t page; size_t size;
	static IOBufferMemoryDescriptor *inTaskWithOptions(int, IOOptionBits, size_t n, int) { auto *d = new IOBufferMemoryDescriptor{(uint8_t *)calloc(1, n), next_page, n}; next_page += n; return d; }
	int refs = 1, wired = 0; int prepare() { wired++; return 0; } void complete() { wired--; } void retain() { refs++; } uint64_t getLength() { return size; } void release() { if (--refs) return; free(at); delete this; } void *getBytesNoCopy() { return at; }
	uint64_t getPhysicalSegment(size_t o, void *, int) { return page + o; } };
typedef IOBufferMemoryDescriptor IOMemoryDescriptor;
static void *IOMalloc(size_t n) { return malloc(n); } static void IOFree(void *p, size_t) { free(p); }
static void bzero2(void *p, size_t n) { memset(p, 0, n); }
#define bzero bzero2
#define OSSynchronizeIO()
static void IOSleep(int) {} static void IODelay(int) {}
struct IOLock { int held; }; static IOLock *IOLockAlloc() { return new IOLock{0}; }
static void IOLockLock(IOLock *l) { CHECK(!l->held); l->held = 1; } static void IOLockUnlock(IOLock *l) { l->held = 0; }
static void IOLockSleep(IOLock *, void *, int) { CHECK(!"would wait for ever"); exit(1); } static void IOLockWakeup(IOLock *, void *, bool) {}
static bool loud;
extern "C" void blade_say(const char *f, ...) { if (loud) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); } }

enum : uint32_t { HOT_STATE = 0x44470, HOT_TBT = 0x44030, HOT_TC = 0x44038, WELLS = 0x45404, WELLS_AUX = 0x45444, AUX_BUSY = 1u << 31, AUX_DONE = 1u << 30,
	AUX_LATE = 1u << 28, AUX_BAD = 1u << 25, AUX_THUNDER = 1u << 11, MONITOR_PORTS = 4, AUX_NATIVE_READ = 9 };
static bool powered(uint32_t at) { return !((at >= 0x63000 && at < 0x64000) || (at >= 0x73000 && at < 0x74000)) || (chip[WELLS / 4] >> 8 & 1); }
static uint32_t follow(uint32_t v, int from, int to) { return (v & ~(1u << to)) | (v >> from & 1) << to; }
struct MonitorChip { volatile uint32_t *regs;
	uint32_t read(uint32_t at) const {
		if (at == HOT_STATE) return hot;
		if (!powered(at)) return 0;
		if (at == 0x72040 || at == 0x73040) return chip[at / 4] += 12;
		if ((at == 0x721ac || at == 0x731ac) && !late) return chip[at / 4] = chip[at / 4 - 4];    // the live address: the one it was told
		return chip[at / 4]; }
	void write(uint32_t at, uint32_t v) const {
		CHECK(powered(at)); written.insert(at);
		if (at == 0x46020) v = follow(follow(v, 27, 26), 31, 30);
		if (at == 0x44fe8 || at == 0x72008 || at == 0x73008) v = follow(v, 31, 30);
		if (at == WELLS || at == WELLS_AUX) { uint32_t n = 0; for (int i = 1; i < 32; i += 2) n |= (v >> i & 1) << i | (v >> i & 1) << (i - 1); v = n; }
		if (at == WELLS) chip[0x42000 / 4] = 0xffffffff;
		if (at >= 0x64300 && at < 0x64700 && !(at & 0xff)) v = (v & ~0x80u) | (v >> 31 ? 0 : 0x80);
		if (at == 0x62540 || at == 0x63540) chip[(at + 4) / 4] = 1u << 25;
		if (at == 0x72058 || at == 0x73058) v = 0;
		chip[at / 4] = v; } };
static int awake;
static bool monitorAwake(const MonitorChip &, bool on) { awake += on ? 1 : -1; return true; }
static void timing(uint8_t *e, int khz, int h, int hb, int v, int vb) { int c = khz / 10; uint8_t d[18] = {(uint8_t)c, (uint8_t)(c >> 8), (uint8_t)h, (uint8_t)hb, (uint8_t)(h >> 8 << 4 | hb >> 8),
	(uint8_t)v, (uint8_t)vb, (uint8_t)(v >> 8 << 4 | vb >> 8), 48, 32, 3 << 4 | 5, 0, 0, 0, 0, 0, 0, 0x1a}; memcpy(e + 54, d, 18); }
static int monitorAsk(const MonitorChip &, uint32_t port, uint32_t, uint32_t at, uint32_t n, uint8_t *to, uint8_t, uint32_t *) {
	if (!(hot >> port & 1)) return -1;
	memset(to, 0, n); tells[port]++;
	if (at == 0) { to[0] = 0x12; to[1] = speeds[port]; to[2] = 0xc4; } if (at == 0x202) { to[0] = to[1] = 0x77; to[2] = 1; } if (at == 0x101) to[0] = 0x84;
	return n; }
static int monitorTell(const MonitorChip &, uint32_t port, uint32_t, uint32_t, const uint8_t *) { return hot >> port & 1 ? 0 : -1; }
static int monitorDescription(const MonitorChip &, uint32_t port, uint8_t e[128]) { memset(e, 0, 128); if (port == 0) timing(e, 543500, 3440, 160, 1440, 70); else timing(e, 241700, 2560, 160, 1440, 41); return 128; }
struct Name { bool right; }; static Name monitorRead(const uint8_t *) { return {true}; }
#include "outside.h"
#include "supply.h"
#include "light.inc"
#include "outside.inc"

static int told[2]; static void changed(void *who) { ++*(int *)who; }
static std::map<uint32_t, uint32_t> shared() { std::map<uint32_t, uint32_t> m; for (uint32_t at : {(uint32_t)HOT_TBT, (uint32_t)HOT_TC, 0x44474u, (uint32_t)WELLS, (uint32_t)WELLS_AUX, 0x46020u, 0x44fe8u, 0x164280u}) m[at] = chip[at / 4]; return m; }
static bool same(const std::map<uint32_t, uint32_t> &a) { bool ok = true; for (auto [at, v] : shared()) if (a.at(at) != v) { printf("%#x: %#x, was %#x\n", at, v, a.at(at)); ok = false; } return ok; }
static uint32_t entry(uint32_t at) { return (uint32_t)(((uint64_t *)((uint8_t *)chip + (8u << 20)))[at >> 12] != 0x1234); }
static bool touched(uint32_t from, uint32_t to) { auto i = written.lower_bound(from); return i != written.end() && *i < to; }

int main(int argc, char **) {
	loud = argc > 1;
	chip = (uint32_t *)calloc(1, 16 << 20);
	for (uint32_t i = 0; i < 1u << 20; i++) ((uint64_t *)((uint8_t *)chip + (8u << 20)))[i] = 0x1234;
	chip[WELLS / 4] = 0xff; chip[0x45008 / 4] = 3u << 30; chip[0x46000 / 4] = 1304; chip[0x51004 / 4] = 2u << 29; chip[0x7027c / 4] = 0x2a90000; chip[0x7017c / 4] = 0x3ff03c0;
	chip[0x164280 / 4] = 0x1e17800; chip[0x44474 / 4] = 0x55; chip[0x44fe8 / 4] = 8u << 19;   /* its tracker setting stays, as with Linux */ chip[0x70180 / 4] = 0x84000008; chip[0x70008 / 4] = 3u << 30;
	const auto before = shared();
	uint64_t window = 0;
	CHECK(outsideReady(&window) && (window & 0xfffffff) == 0x08000000 && entry(0x0dfff000) && !entry(0x0e000000));
	for (int i = 0; i < 2; i++) { outsideListen(i, changed, &told[i]); outside_state[i].wanted = true; }
	// both on
	written.clear(); CHECK(lightBest(light_state[0], true, true, false) == kIOReturnSuccess);
	CHECK(light_state[0].port == 0 && !touched(0x63000, 0x64000) && !touched(0x73000, 0x74000) && chip[WELLS / 4] == 0xff);
	const uint32_t first_blocks = chip[0x7227c / 4]; written.clear();
	CHECK(lightBest(light_state[1], true, true, false) == kIOReturnSuccess);
	CHECK(light_state[1].port == 1 && !touched(0x60000, 0x63000) && !touched(0x70000, 0x73000) && chip[WELLS / 4] == 0x3ff);
	CHECK(first_blocks == (1535u << 16 | 1024) && chip[0x7227c / 4] == first_blocks && chip[0x7327c / 4] == (2047u << 16 | 1536));
	CHECK(chip[0x4614c / 4] == 5u << 28 && chip[0x46148 / 4] == 4u << 28 && written.count(0x420d8) && !written.count(0x420cc) && written.count(0x4bc80) && written.count(0x4527c));
	CHECK((chip[0x7219c / 4] == 0x74000000) && (chip[0x7319c / 4] == 0x7a000000));
	BladeOutsideScreen a, b; CHECK(outsideScreen(0, &a) && outsideScreen(1, &b) && a.timing.across == 3440 && a.timing.khz == 543500 && b.timing.across == 2560);
	// pictures: each into its own
	uint32_t row = 0; for (int go = 0; go < 9; go++) for (uint32_t i = 0; i < 2; i++) {
		uint8_t *to = outsideBegin(i, i ? 2560 : 3440, 1440, &row); CHECK(to); if (to) memset(to, i + 1, row * 1440); outsideEnd(i, true);
		const uint32_t shows = chip[(i ? 0x7319c : 0x7219c) / 4]; CHECK(shows >= (i ? 0x7a000000 : 0x74000000) && shows < (i ? 0x80000000 : 0x7a000000)); }
	CHECK(!outsideBegin(0, 2560, 1440, &row) && !outsideBegin(1, 3440, 1440, &row));
	// macOS's own pictures, without a copy: the latched one and the told one keep their memory, others are let go
	{
		IOBufferMemoryDescriptor *m[7]; for (auto &each : m) each = IOBufferMemoryDescriptor::inTaskWithOptions(0, 0, 13824 * 1440 + 4096, 4096);
		const auto place = [](int i) { return (chip[0x7219c / 4] - 0x80000000u) / 0x2000000u + 0 * i; };
		for (int go = 0; go < 9; go++) { IOBufferMemoryDescriptor *x = m[go % 3]; CHECK(outsideDirect(0, x, 4096, 3440, 1440, 13824) && outsideSettled(0) && chip[0x72188 / 4] == 216);
			CHECK(((uint64_t *)((uint8_t *)chip + (8u << 20)))[chip[0x7219c / 4] >> 12] == (x->page + 4096 | 1)); CHECK(place(0) < 3); }
		CHECK(m[0]->wired == 1 && m[1]->wired == 1 && m[2]->wired == 1 && m[0]->refs == 2);
		late = true; const uint32_t was = chip[0x7219c / 4]; CHECK(outsideDirect(0, m[3], 0, 3440, 1440, 13824) && !outsideSettled(0) && chip[0x721ac / 4] == was);   // not yet turned
		CHECK(outsideDirect(0, m[4], 0, 3440, 1440, 13824) && outsideDirect(0, m[5], 0, 3440, 1440, 13824) && m[2]->wired == 1 && m[5]->wired == 1);
		late = false; chip[0x721ac / 4] = chip[0x7219c / 4]; CHECK(outsideSettled(0));
		int wired = 0; for (auto *each : m) wired += each->wired; CHECK(wired == 4);
		// what does not fit is refused and changes nothing
		const uint32_t shows = chip[0x7219c / 4];
		CHECK(!outsideDirect(0, m[0], 64, 3440, 1440, 13824) && !outsideDirect(0, m[0], 0, 3440, 1440, 13800) && !outsideDirect(0, m[0], 8192, 3440, 1440, 13824) && !outsideDirect(0, m[0], 0, 2560, 1440, 13824) &&
		    !outsideDirect(0, nullptr, 0, 3440, 1440, 13824) && !outsideDirect(0, m[0], 0, 3440, 1440, 13696) && chip[0x7219c / 4] == shows);
		outside_direct = false; CHECK(!outsideDirect(0, m[0], 0, 3440, 1440, 13824)); outside_direct = true;
		// a copy after it: the line length changes too, and macOS's memory is given back
		for (int go = 0; go < 3; go++) { CHECK(outsideBegin(0, 3440, 1440, &row)); outsideEnd(0, true); }
		CHECK(chip[0x72188 / 4] == row / 64 && chip[0x7219c / 4] < 0x7a000000); for (auto *each : m) CHECK(each->wired == 0 && each->refs == 1);
		// one that is not used any more is let go; dark and light again; WindowServer goes; the pipe stops
		for (int go = 0; go < 130; go++) CHECK(outsideDirect(0, m[go ? go % 2 : 6], 0, 3440, 1440, 13824)); CHECK(m[6]->wired == 0);
		outsideRest(0, true); chip[0x72188 / 4] = 0; outsideRest(0, false); CHECK(chip[0x72188 / 4] == 216 && chip[0x7219c / 4] >= 0x80000000 && chip[0x72180 / 4] == 0x84000008);
		CHECK(outsideDirect(1, m[2], 0, 2560, 1440, 10240) && chip[0x7319c / 4] >= 0x88000000); outsideHome(1); CHECK(m[2]->wired == 0 && chip[0x7319c / 4] == 0x7a000000);
		outsideHome(0); CHECK(chip[0x7219c / 4] == 0x74000000 && m[0]->wired == 0 && m[1]->wired == 0 && chip[0x72188 / 4] == row / 64);
		CHECK(outsideDirect(0, m[0], 0, 3440, 1440, 13824)); lightOff(light_state[0]); CHECK(m[0]->wired == 0 && m[0]->refs == 1);
		for (uint32_t at = 0x80000000; at < 0x90000000; at += 4096) if (((uint64_t *)((uint8_t *)chip + (8u << 20)))[at >> 12] != outside_state[0].nowhere) { CHECK(!"macOS's page stayed in the table"); break; }
		CHECK(lightBest(light_state[0], true, true, false) == kIOReturnSuccess); for (auto *each : m) each->release();
	}
	// the first one is unplugged: the second stays as it is
	const uint32_t shows = chip[0x7319c / 4]; hot = 2; written.clear(); told[0] = told[1] = 0;
	for (int i = 0; i < 2; i++) { outsideWatch(0); outsideWatch(1); }
	CHECK(!outsideScreen(0, nullptr) && outsideScreen(1, nullptr) && told[0] == 1 && told[1] == 0 && !touched(0x73000, 0x74000) && !touched(0x63000, 0x64000));
	CHECK((chip[0x46020 / 4] >> 30 & 1) && (chip[0x44fe8 / 4] >> 30 & 1) && chip[WELLS / 4] == 0x3ff && awake == 1 && chip[0x73008 / 4] >> 31 && chip[0x7319c / 4] == shows && !(chip[0x72008 / 4] >> 31));
	CHECK(!entry(0x74000000) && entry(0x7a000000));
	for (int i = 0; i < 20; i++) { outsideWatch(0); outsideWatch(1); } CHECK(!outsideScreen(0, nullptr) && light_state[0].map == nullptr);
	hot = 3; for (int i = 0; i < 8; i++) { outsideWatch(0); outsideWatch(1); } CHECK(outsideScreen(0, nullptr) && light_state[0].port == 0 && told[0] == 2 && told[1] == 0);
	// all off in either order: the shared parts as they were
	for (int turn = 0; turn < 2; turn++) {
		lightOff(light_state[turn]); CHECK(awake == 1); lightOff(light_state[1 - turn]);
		CHECK(same(before) && awake == 0 && !(chip[0x73008 / 4] >> 31) && !(chip[0x72008 / 4] >> 31));
		for (uint32_t at = 0x74000000; at < 0x80000000; at += 4096) if (entry(at)) { CHECK(!"a picture stayed in the table"); break; }
		CHECK(lightBest(light_state[0], true, true, false) == kIOReturnSuccess && lightBest(light_state[1], true, true, false) == kIOReturnSuccess);
	}
	lightOff(light_state[0]); lightOff(light_state[1]);
	// the wide one on the slow line: the other goes first at its speed, the wide one at 60
	speeds[0] = 0x0a; CHECK(lightBest(light_state[0], true, true, false) == kIOReturnSuccess && light_state[0].port == 1 && lightBest(light_state[1], true, true, false) == kIOReturnSuccess && light_state[1].port == 0);
	CHECK(outsideScreen(1, &b) && b.timing.across == 3440 && b.timing.khz == 319750);
	lightOff(light_state[0]); lightOff(light_state[1]); CHECK(same(before));
	// one monitor only
	hot = 2; CHECK(lightBest(light_state[0], true, true, false) == kIOReturnSuccess && lightBest(light_state[1], true, true, true) == kIOReturnNoDevice && outsideScreen(0, nullptr) && awake == 1);
	lightOff(light_state[0]); CHECK(same(before) && awake == 0);
	// dark from the start of macOS: nothing is woken without a monitor; one that comes is lit, five bad tries end, another monitor begins anew
	hot = 0; for (OutsideState &each : outside_state) each.failures = 0;
	written.clear(); for (int i = 0; i < 40; i++) { outsideWatch(0); outsideWatch(1); } CHECK(awake == 0 && !touched(0x138124, 0x138130) && !touched(0x60000, 0x80000) && written.size() <= 2);
	hot = 2; for (int i = 0; i < 9; i++) { outsideWatch(0); outsideWatch(1); } CHECK((outsideScreen(0, nullptr) != outsideScreen(1, nullptr)) && awake == 1);
	hot = 3; for (int i = 0; i < 9; i++) { outsideWatch(0); outsideWatch(1); } CHECK(outsideScreen(0, &a) && outsideScreen(1, &b) && a.timing.across != b.timing.across);
	hot = 0; for (int i = 0; i < 9; i++) { outsideWatch(0); outsideWatch(1); } CHECK(!outsideScreen(0, nullptr) && !outsideScreen(1, nullptr) && awake == 0);
	speeds[1] = 1; hot = 2; tells.clear(); for (int i = 0; i < 80; i++) { outsideWatch(0); outsideWatch(1); } const uint32_t tried = tells[1]; for (int i = 0; i < 80; i++) { outsideWatch(0); outsideWatch(1); }
	CHECK(tried > 0 && tells[1] == tried && !outsideScreen(0, nullptr)); hot = 0; for (int i = 0; i < 9; i++) { outsideWatch(0); outsideWatch(1); }
	speeds[1] = 0x14; hot = 2; for (int i = 0; i < 9; i++) { outsideWatch(0); outsideWatch(1); } CHECK(outsideScreen(0, nullptr) || outsideScreen(1, nullptr));
	lightOff(light_state[0]); lightOff(light_state[1]); outsidePlugsBack(); CHECK(same(before) && awake == 0);
	// a chip without pipe D
	hot = 3; chip[0x51000 / 4] = 1u << 22; CHECK(lightBest(light_state[0], true, true, false) == kIOReturnSuccess && lightBest(light_state[1], true, true, false) == kIOReturnUnsupported && outsideScreen(0, nullptr));
	lightOff(light_state[0]); CHECK(same(before));
	// never the built-in screen's
	CHECK(chip[0x70180 / 4] == 0x84000008 && chip[0x7027c / 4] == 0x2a90000);
	printf("%s\n", wrong ? "WRONG" : "right"); return wrong != 0;
}

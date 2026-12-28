// rootprobe/screen_off.inc against a pretend chip and panel. The panel forgets everything without power; the port trains only if every step before it was right.
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
static int wrong;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); wrong++; } } while (0)
struct IOLock {}; static void IOLockLock(IOLock *) {} static void IOLockUnlock(IOLock *) {}
static uint64_t now_us; static bool blade_screen_no_sleep; static void IODelay(unsigned us) { now_us += us; }
static void IOSleep(unsigned ms) { if (blade_screen_no_sleep) __builtin_trap(); now_us += ms * 1000ull; } static uint64_t gpu_now() { return now_us * 1000; }
static std::map<uint32_t, uint32_t> reg; static uint8_t sink[0x800]; static uint64_t panel_off_at, panel_on_at, pipe_since; static bool panel_on = true, frames_dead, forgetful, pipe_stuck; static int bad_trainings;
static bool pll() { return reg[0x46010] >> 31 && reg[0x46010] >> 27 & 1; }
static bool pipe() { return reg[0x70008] >> 31 && reg[0x60400] >> 31 && pll() && reg[0x46140] == 0x10000000; }
static bool sending(uint32_t pattern) { return reg[0x64000] >> 31 && reg[0x60540] >> 31 && (reg[0x60540] >> 8 & 7) == pattern && pll() && !(reg[0x164280] & 1u << 10) && !(reg[0x164280] & 3) && (reg[0x45454] & 2) && (reg[0x162888] == 0x98) && reg[0x46140]; }
static bool trained;
struct blade_gpu { void *regs = this;
	uint32_t read(uint32_t at) {
		if (at == 0xc7200) return panel_on ? (now_us - panel_on_at > 200000 ? 0x80000008 : 0x90000009) : (now_us - panel_off_at < 50000 ? 0xa0000000 : now_us - panel_off_at < 550000 ? 0x08000000 : 0);
		if (at == 0x46010) return (reg[at] & ~(5u << 28 & ~(1u << 28)) & ~(1u << 30 | 1u << 26)) | (pll() ? 1u << 30 : 0) | (reg[at] >> 27 & 1) << 26;
		if (at == 0x45454 || at == 0x45444) return (reg[at] & ~1u) | (reg[at] >> 1 & 1);
		if (at == 0x70008) return (reg[at] & ~(1u << 30)) | ((reg[at] >> 31) || pipe_stuck) << 30;
		if (at == 0x64000) return (reg[at] & ~0x80u) | (reg[at] >> 31 ? 0 : 0x80);
		if (at == 0x70040) return pipe() && !frames_dead ? (uint32_t)(now_us / 8333) : 5;
		return reg[at]; }
	void write(uint32_t at, uint32_t v) {
		if (at == 0x60400 && (reg[0x70008] >> 31) && !(v >> 31)) { printf("function off under a running pipe\n"); wrong++; }
		if (at == 0x46010 && !(v >> 31) && (reg[0x64000] >> 31)) { printf("clock off under a running port\n"); wrong++; }
		if (at == 0x46010 && v >> 31 && !(reg[at] >> 27 & 1)) { printf("clock on without its power\n"); wrong++; }
		if (at == 0x164280 && (reg[at] & 1u << 10) && !(v & 1u << 10) && ((reg[at] ^ v) & 3)) { printf("choice and gate in one write\n"); wrong++; }
		if (at == 0xc7204) { const bool on = v & 1; if (on && !panel_on) { if (now_us - panel_off_at < 550000) { printf("panel on too early\n"); wrong++; } panel_on_at = now_us; }
			if (!on && panel_on) { if (reg[0x70008] >> 31 || reg[0x64000] >> 31) { printf("panel off under a picture\n"); wrong++; } panel_off_at = now_us; memset(sink + 0x100, 0, 0x700); trained = false; } panel_on = on; }
		if (at == 0x64000 && v >> 31 && !(reg[at] >> 31) && (reg[0x60540] >> 8 & 7) != 0) { printf("port on without pattern 1\n"); wrong++; }
		reg[at] = v; } } blade_gpu_chip;
static bool answers() { if (reg[0x45504] & 3) __builtin_trap(); return panel_on && now_us - panel_on_at > 210000 && (reg[0x45444] & 2); }
static bool blade_dpcd_read_locked(uint32_t at, uint8_t *to, uint32_t n) { if (!answers()) return false;
	const bool ready = sink[0x600] == 1 && sink[0x101] == 0x84 && sink[0x115] == 5 && sink[0x108] == 1 && sink[0x10a] == 1 && !memcmp(sink + 0x103, "\1\2\1\2", 4);
	if (at == 0x202 && panel_on_at) { const uint8_t p = sink[0x102]; bool cr = ready && ((p == 0x21 && sending(0)) || (p == 0x23 && sending(4))) && (p != 0x21 || !bad_trainings || !bad_trainings--);
		if (!p && trained) { memcpy(to, "\x77\x77\1", n); return true; } uint8_t s[3] = {(uint8_t)(cr ? p == 0x23 ? 0x77 : 0x11 : 0), (uint8_t)(cr ? p == 0x23 ? 0x77 : 0x11 : 0), (uint8_t)(cr && p == 0x23)}; if (cr && p == 0x23) trained = true; memcpy(to, s, n); return true; }
	memcpy(to, sink + at, n); return true; }
static bool blade_dpcd_write_locked(uint32_t at, const uint8_t *in, uint32_t n) { if (!answers()) return false; memcpy(sink + at, in, n); return true; }
static IOLock lock_, *blade_bl_lock = &lock_; static void (*blade_screen_deep_stop)(void); static bool blade_bl_dark = true, blade_planes_off = true;
#include "../rootprobe/screen_deep.inc"
typedef void *thread_t; typedef int wait_result_t; enum { KERN_SUCCESS }; static int kernel_thread_start(void (*)(void *, wait_result_t), void *, thread_t *) { return 1; } static void thread_deallocate(thread_t) {}
static void blade_say(const char *, ...) {} static bool PE_parse_boot_argn(const char *, void *, size_t) { return false; } static void *IOMallocData(size_t n) { return malloc(n); } static void IOFreeData(void *p, size_t) { free(p); }
static uint32_t blade_bl_slept; static int file_there, wishes;
static uint64_t msr[0x700]; extern "C" int rdmsr64_carefully(uint32_t m, uint64_t *v) { *v = msr[m]; return 0; }
static char noted[300]; static int notes, paused; static void IOLog(const char *, const char *l) { snprintf(noted, sizeof noted, "%s", l); notes++; }
#include "../rootprobe/screen_dark.inc"
extern "C" void blade_apps_dark(void) { paused = 1; } extern "C" void blade_apps_lit(void) { paused = 0; }
extern "C" bool blade_display_file(uint8_t *to, size_t) { *to = 7; return file_there; } extern "C" int blade_rest_dark(void) { return wishes++, 0; }
static void steps(int n) { while (n--) blade_dark_step(blade_dark_is); }
static void lit() {
	reg.clear(); memset(sink, 0, sizeof sink); panel_on = true; panel_on_at = 0; now_us = 9000000; panel_off_at = 0; trained = true; blade_off = {}; blade_deep_now = blade_deep_flags = blade_deep_changed = 0; bad_trainings = 0; frames_dead = false; pipe_stuck = false;
	reg[0x70008] = 0xc0000024; reg[0x60400] = 0x8a000106; reg[0x60540] = 0x80040300; reg[0x64000] = 0x80000007; reg[0x46140] = 0x10000000; reg[0x46010] = 0xcc000000; reg[0x164280] = 0x1800; reg[0x45454] = reg[0x45444] = 3; reg[0xc7204] = 0x63;
	reg[0x45400] = 0x55; reg[0x45404] = 0xff;
	for (uint32_t a : blade_off_places) reg[a] = a * 3; reg[0x162888] = 0x98; reg[0x71008] = 0;
	const uint8_t caps[16] = {0x14, 0, 0xc4, 0x41, 0, 0, 1, 0, 2, 0, 0, 0, 0, 0xb, 0, 0}; memcpy(sink, caps, 16); sink[0x101] = 0x84; sink[0x108] = 1; sink[0x10a] = 1; sink[0x115] = 5; memcpy(sink + 0x103, "\1\2\1\2", 4);
	sink[0x202] = sink[0x203] = 0x77; sink[0x204] = 1; sink[0x721] = 2; sink[0x722] = 3; sink[0x723] = 0x44; sink[0x70] = 3; blade_deep_flags = DEEP_LOADED; }
static bool same(const std::map<uint32_t, uint32_t> &a) { bool ok = true; for (auto &[at, v] : a) if (blade_gpu_chip.read(at) != v && at != 0x70040) { printf("  %#x: %#x, was %#x\n", at, blade_gpu_chip.read(at), v); ok = false; } return ok; }
static std::map<uint32_t, uint32_t> all() { std::map<uint32_t, uint32_t> m; for (auto &[at, v] : std::map(reg)) m[at] = blade_gpu_chip.read(at); m.erase(0x45504); return m; }
int main() {
	blade_dark_start(); CHECK(blade_dark_off == 20);
	for (int crash = 0; crash < 2; crash++) {
		lit(); blade_screen_no_sleep = false; const auto start = all();
		CHECK(!blade_screen_deep_ask(7) && blade_off.off && !panel_on && !(reg[0x46010] >> 27 & 0x11) && !(reg[0x45454] & 2) && (reg[0x45504] & 3) == 2 && !(reg[0x70008] >> 31) && !(reg[0x45404] & 0x2a0));
		now_us += crash ? 1000 : 13000000; if (crash) blade_screen_no_sleep = true;
		if (!crash) { reg[0x60030] = 0; reg[0x162994] = 7; }                                        // what the rest lost is written again
		blade_screen_deep_stop(); CHECK(!blade_off.off && trained && panel_on && !(reg[0x45504] & 3) && !blade_deep_changed && !(blade_deep_flags & (DEEP_FAILED | DEEP_BLACK)));
		CHECK(same(start) && sink[0x721] == 2 && sink[0x722] == 3 && sink[0x723] == 0x44 && sink[0x102] == 0 && blade_off_said[1] == 1 && blade_off_said[6] == (crash ? 0 : 2) && blade_off_said[0] == 10 && blade_off_said[7] < 1500);
	}
	blade_screen_no_sleep = false;
	lit(); auto start = all(); CHECK(!blade_screen_deep_ask(7)); bad_trainings = 12; blade_screen_deep_stop(); CHECK(blade_off_said[1] == 2 && !blade_off.off && same(start) && !(blade_deep_flags & DEEP_FAILED));       // the second try helps
	lit(); CHECK(!blade_screen_deep_ask(7)); frames_dead = true; blade_screen_deep_stop(); CHECK((blade_deep_flags & DEEP_BLACK) && blade_off_said[1] == 3 && blade_screen_deep_ask(1) == EBUSY);
	lit(); start = all(); pipe_stuck = true; CHECK(blade_screen_deep_ask(7) == EIO && !blade_off.off && panel_on && same(start));                    // a pipe that does not stop
	const std::pair<uint32_t, uint32_t> strange[] = {{0x60400, 0x92000106}, {0x64000, 0x80000003}, {0x60540, 0x88040300}, {0x164280, 0x1802}, {0x68180, 1u << 31}, {0x46010, 0}, {0x45454, 0}, {0xc7204, 0}};
	for (auto [at, v] : strange) { lit(); reg[at] = v; start = all(); CHECK(blade_screen_deep_ask(7) == EIO && !blade_off.off && panel_on && same(start)); }      // not as expected: nothing is touched
	lit(); sink[0x203] = 0x70; panel_on_at = 0; start = all(); CHECK(blade_screen_deep_ask(7) == EIO && same(start));
	lit(); CHECK(!blade_screen_deep_ask(7) && !blade_screen_deep_ask(0) && !blade_off.off && trained);
	// it comes back at a later key if the first three tries failed
	lit(); start = all(); CHECK(!blade_screen_deep_ask(7)); bad_trainings = 1000; blade_screen_deep_stop(); CHECK((blade_deep_flags & DEEP_BLACK) && blade_off.off); bad_trainings = 0; blade_screen_deep_stop(); CHECK(!blade_off.off && !(blade_deep_flags & DEEP_BLACK) && same(start));
	// by itself: after 20 dark seconds, once, and never while it is lit
	lit(); blade_bl_dark = false; steps(50); CHECK(!blade_off.off); blade_bl_dark = true; blade_bl_slept++; blade_dark_is.file = true; steps(4); CHECK(!blade_off.off); steps(1); CHECK(blade_off.off && wishes == 1); steps(100); CHECK(wishes == 1);
	blade_screen_deep_stop(); blade_bl_dark = false; steps(1); blade_bl_dark = true; blade_bl_slept++; steps(4); CHECK(!blade_off.off); blade_bl_slept++; steps(4); CHECK(!blade_off.off); steps(2); CHECK(blade_off.off && wishes == 2); blade_screen_deep_stop();
	lit(); blade_bl_slept++; reg[0x72008] = 1u << 31; steps(8); CHECK(!blade_off.off && blade_dark_is.pause && !blade_dark_is.failed); reg[0x72008] = 0; steps(14); CHECK(blade_off.off && wishes == 3); blade_screen_deep_stop();      // an outside monitor: asked again later
	lit(); blade_bl_slept++; blade_dark_off = 0; steps(100); CHECK(!blade_off.off); blade_dark_off = 20; reg[0x68180] = 1u << 31; steps(20); CHECK(blade_dark_is.failed == 3 && !blade_off.off && panel_on);       // not as expected: three times, then never
	blade_dark_is = {}; lit(); blade_bl_slept++; steps(20); CHECK(!blade_off.off && blade_dark_is.failed == 3 && !blade_dark_is.file);                    // no file
	// under a closed lid sooner, and what the fan is told
	blade_dark_is = {}; blade_dark_is.file = true; lit(); blade_bl_slept++; blade_bl_dark = true; blade_lid_shut = 1; steps(1); CHECK(!blade_off.off && blade_dark_alone() == 2); steps(1); CHECK(blade_off.off && blade_dark_alone() == 2);
	blade_screen_deep_stop(); blade_lid_shut = 0; CHECK(blade_dark_alone() == 1); reg[0x72008] = 1u << 31; CHECK(!blade_dark_alone()); reg[0x72008] = 0; blade_bl_dark = false; CHECK(!blade_dark_alone());
	blade_bl_dark = true; blade_lid_shut = 1; blade_dark_off = 0; blade_bl_slept++; steps(9); CHECK(!blade_off.off); blade_dark_off = 20; blade_lid_shut = 0;
	// the moving screen saver pauses only while the screen is really off
	blade_deep_now = 0; blade_bl_dark = true; blade_dark_after(); CHECK(!paused); blade_deep_now = 7; blade_dark_after(); CHECK(paused); blade_bl_dark = false; blade_dark_after(); CHECK(!paused && !notes);
	// the record: ten minutes at 6.6 W, a counter that runs over, C8 at 40 %; then two minutes and the end; less than a minute says nothing
	msr[0x606] = 14 << 8; msr[0x64d] = 0xfffff000; blade_bl_dark = true; blade_dark_was = {}; blade_dark_after();
	msr[0x10] += 1000000; msr[0x630] += 400000; msr[0x64d] = (uint32_t)(msr[0x64d] + 3960u * 16384); for (int i = 0; i < 120; i++) blade_dark_after();
	CHECK(notes == 1 && !strcmp(noted, "blade-dark: 600 s, laptop 6.6 W, chip 0.0, cores 0.0, graphics 0.0, C2 0 C3 0 C6 0 C7 0 C8 40 C9 0 C10 0\n")); if (notes != 1 || !strstr(noted, "6.6")) puts(noted);
	msr[0x10] += 1000; msr[0x64d] += 120u * 16384 * 12; for (int i = 0; i < 23; i++) blade_dark_after(); CHECK(notes == 1); blade_bl_dark = false; blade_dark_after(); CHECK(notes == 2 && strstr(noted, "120 s, laptop 12.0 W") && strstr(noted, ", end\n"));
	blade_bl_dark = true; for (int i = 0; i < 5; i++) blade_dark_after(); blade_bl_dark = false; blade_dark_after(); CHECK(notes == 2 && !blade_dark_was.open); blade_deep_now = 0;
	puts(wrong ? "WRONG" : "right"); return wrong != 0;
}

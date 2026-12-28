// rootprobe/screen_deep.inc against a pretend chip: the firmware file is read strictly, the trial runs only in the dark, and everything comes back.
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>
static int wrong;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); wrong++; } } while (0)
struct IOLock {}; static int locked; static void IOLockLock(IOLock *) { if (locked++) __builtin_trap(); } static void IOLockUnlock(IOLock *) { locked--; }
static void IODelay(unsigned) {}
static std::map<uint32_t, uint32_t> reg; static int stubborn; static uint32_t broken; static int writes;
struct blade_gpu { void *regs = this;
	uint32_t read(uint32_t at) { if (at == broken) return 0x5555; return reg[at]; }
	void write(uint32_t at, uint32_t v) { writes++; if (at == 0x45504 && stubborn) { stubborn--; return; } reg[at] = v;
		if (at == 0x45400 || at == 0x45404) { uint32_t s = (reg[0x45400] | reg[0x45404]) >> 1 & 0x155; for (uint32_t a : {0x45400u, 0x45404u}) reg[a] = (reg[a] & 0x2aa) | s; } } } blade_gpu_chip;
static IOLock lock_, *blade_bl_lock = &lock_; static void (*blade_screen_deep_stop)(void); static bool blade_bl_dark, blade_planes_off;
static bool blade_dpcd_read_locked(uint32_t at, uint8_t *to, uint32_t n) { if (reg[0x45504] & 3) __builtin_trap(); memset(to, (int)(at & 0xff), n); return true; }
static bool blade_screen_no_sleep; static void IOSleep(unsigned) {} static uint64_t gpu_now() { return 0; } static bool blade_dpcd_write_locked(uint32_t, const uint8_t *, uint32_t) { return true; }
#include "../rootprobe/screen_deep.inc"
static std::vector<uint8_t> pretend() {
	std::vector<uint8_t> f(528 + 256 + 1024); auto put = [&](size_t at, uint32_t v) { memcpy(&f[at], &v, 4); };
	put(4, 32); f[128] = 100; f[129] = 2; put(140, 1); f[146] = f[147] = '*'; f[532] = 64; f[533] = 3; put(540, 200); put(548, 0x80000); put(620, 3);
	put(624, 0x8f034); put(628, 0x8f038); put(632, 0x8f004); put(704, 0xc003b400); put(708, 0xc003bf00); put(712, 0x1234);
	for (uint32_t i = 0; i < 200; i++) put(784 + i * 4, i * 77 + 1);
	return f; }
int main(int n, char **v) {
	dmc_program p; auto f = pretend(); CHECK(dmc_read(f.data(), f.size(), &p) && p.words == 200 && p.at == 784 && p.settings == 3 && p.what[0] == 0xc003b400 && p.what[1] == DMC_EVENT_NEVER && p.what[2] == 0x1234);
	for (size_t cut : {0u, 100u, 527u, 780u, 1580u}) { std::vector<uint8_t> s(f.begin(), f.begin() + cut); CHECK(!dmc_read(s.data(), s.size(), &p)); }
	auto bad = [&](size_t at, uint32_t x) { auto b = f; memcpy(&b[at], &x, 4); return !dmc_read(b.data(), b.size(), &p); };
	CHECK(bad(4, 31) && bad(140, 33) && bad(140, 0) && bad(148, 0x7fffffff) && bad(148, 5000) && bad(540, 0) && bad(540, 0xffffffff) && bad(540, 300) && bad(548, 0x70000) && bad(620, 21) && bad(624, 0x45504) && bad(624, 0x8f035));
	for (uint32_t i = 0, r = 1; i < 200000; i++) { auto b = f; r = r * 1664525 + 1013904223; b[(r >> 8) % 784] = (uint8_t)r; dmc_read(b.data(), b.size(), &p); }     // never outside the file (sanitizer)
	if (n > 1) { FILE *h = fopen(v[1], "rb"); std::vector<uint8_t> real(30000); real.resize(fread(real.data(), 1, 30000, h)); fclose(h);
		CHECK(dmc_read(real.data(), real.size(), &p) && p.words == 4460 && p.settings == 9 && p.what[0] == 0x86fc0 && p.what[5] == DMC_EVENT_NEVER && p.what[7] == DMC_EVENT_NEVER && p.what[1] == 0xc003b400); }
	CHECK(!dmc_read(f.data(), 0, &p) && blade_screen_deep_file(f.data(), 100) == EINVAL);
	reg[0x45400] = 0x3ff; reg[0x45404] = 0x3ff; reg[0x46000] = 7; const auto start = reg;
	CHECK(blade_screen_deep_ask(1) == EBUSY && reg == start); blade_bl_dark = blade_planes_off = true;
	CHECK(blade_screen_deep_ask(1) == EIO && !blade_deep_now && blade_screen_deep_ask(2) == EINVAL && blade_screen_deep_ask(5) == EINVAL);        // no file yet
	CHECK(!blade_screen_deep_file(f.data(), (uint32_t)f.size()) && !blade_screen_deep_file(f.data(), (uint32_t)f.size())); f[800]++; CHECK(blade_screen_deep_file(f.data(), (uint32_t)f.size()) == EBUSY);
	reg[0x72008] = 1u << 31; CHECK(blade_screen_deep_ask(1) == EBUSY); reg[0x72008] = 0;
	broken = 0x80010; CHECK(blade_screen_deep_ask(1) == EIO && !reg[0x8f038] == false && !(reg[0x45504] & 3) && reg[0x8f004] == 0); broken = 0;
	stubborn = 3; CHECK(!blade_screen_deep_ask(1) && (reg[0x45504] & 3) == 2 && reg[0x80000] == 1 && reg[0x8f034] == 0xc003b400 && reg[0x8f004] == 0x1234 && (reg[0x45404] & 0x3ff) == 0x3ff);
	CHECK(!blade_screen_deep_ask(3) && (reg[0x45504] & 3) == 2 && (reg[0x45404] & 0x3ff) == 0x0f && (reg[0x45400] & 0x3ff) == 0x0f);
	uint32_t o[DEEP_WORDS]; blade_screen_deep_look(o); CHECK(o[0] == (3 | DEEP_LOADED) && o[1] == 0 && (o[4] & 0xff) == 0x70);
	stubborn = 2; blade_screen_deep_stop(); CHECK(!(reg[0x45504] & 3) && reg[0x45404] == 0x3ff && reg[0x45400] == 0x3ff && !blade_deep_now && !blade_deep_changed && !(blade_deep_flags & DEEP_FAILED));
	writes = 0; blade_screen_deep_stop(); CHECK(!writes);                                   // a second end does nothing
	CHECK(!blade_screen_deep_ask(1)); reg[0x46000] = 9; blade_screen_deep_stop(); CHECK(blade_deep_changed == 1);
	CHECK(!blade_screen_deep_ask(1)); stubborn = 1000; blade_screen_deep_stop(); CHECK(blade_deep_flags & DEEP_FAILED); stubborn = 0; CHECK(blade_screen_deep_ask(1) == EBUSY && !locked);      // it went wrong once: not again
	puts(wrong ? "WRONG" : "right"); return wrong != 0;
}

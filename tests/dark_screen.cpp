// rootprobe/supply.inc and screen_rest.inc against a pretend chip: a lit screen has the firmware's settings, a dark one reads nothing.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
static int wrong, wanted_arg = 3;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); wrong++; } } while (0)
struct IOLock {}; static int locked; static void IOLockLock(IOLock *) { locked++; } static void IOLockUnlock(IOLock *) { locked--; }
static uint64_t now_ns; static uint64_t gpu_now() { return now_ns; } static void IODelay(unsigned us) { now_ns += us * 1000ull; } static void IOSleep(unsigned ms) { now_ns += ms * 1000000ull; }
static void blade_say(const char *, ...) {}
static bool PE_parse_boot_argn(const char *n, void *to, size_t) { if (strcmp(n, "blade-screen-rest")) return false; *(uint32_t *)to = wanted_arg; return true; }
static std::map<uint32_t, uint32_t> reg, live;           // live: what the chip works with; armed by the address registers
static int plane_moves; static bool overlap;
static void arm(uint32_t from) { for (uint32_t a = from; a < from + 0x80; a += 4) live[a] = reg[a];
	const uint32_t p = live[0x7027c], c = live[0x7017c]; if ((live[0x70180] >> 31) && (live[0x70080] & 0x3f) && (p >> 16 & 0x7ff) >= (c & 0x7ff)) overlap = true; }
struct blade_gpu { void *regs = this;
	uint32_t read(uint32_t at) { if (at == 0x70040) return (uint32_t)(now_ns / 8333333); if (at == 0x138124) return 0; if (at == 0x138128) return reg[at] ? 0x6356 : 0x36360300; return reg[at]; }
	void write(uint32_t at, uint32_t v) { reg[at] = v; if (at == 0x7019c) { for (uint32_t a = 0x70240; a < 0x70280; a += 4) live[a] = reg[a]; live[0x70180] = v ? reg[0x70180] : 0; arm(0x70200); plane_moves++; }
		if (at == 0x70084) { live[0x70080] = reg[0x70080]; arm(0x70100); live[0x70180] = live[0x70180]; } } } blade_gpu_chip;
static IOLock lock_, *blade_bl_lock = &lock_; static void (*blade_screen_planes)(bool); static int pages_, *blade_pointer_pages = &pages_;
enum { POINTER_SIDE = 256, POINTER_AT = 0x70000000, POINTER_SLOT = 0x40000 }; static uint32_t blade_pointer_slot, blade_pointer_control = 0x27, blade_flip_told = 0x71000000;
static bool blade_planes_off; static uint32_t blade_planes_control;
#include "../rootprobe/supply.inc"
#include "../rootprobe/screen_rest.inc"
int main() {
	auto &g = blade_gpu_chip; reg[0x60000] = 2719u << 16 | 2399; reg[0x6000c] = 1635u << 16 | 1599; reg[0x6001c] = 2399u << 16 | 1599; reg[0x45008] = 3u << 30;
	reg[0x70180] = 0x84000008; reg[0x7027c] = 0x2a90000; reg[0x7017c] = 0x3ff03c0; reg[0x70240] = 0x80008028; reg[0x70140] = 0x80008010; reg[0x70080] = 0x27;
	blade_supply_start(9600); g.write(0x7019c, blade_flip_told); g.write(0x70084, POINTER_AT); reg.erase(0x70058);
	const auto lit = reg; const auto lit_live = live; const int moves = plane_moves;
	blade_flip_told = 0; blade_screen_rest_start(); CHECK(blade_screen_planes && blade_planes_wanted);      // as at a real start: no picture was shown yet
	blade_screen_planes(false); CHECK(!blade_planes_off && reg == lit); blade_flip_told = 0x71000000;
	CHECK(blade_screen_planes && blade_screen_rest_asked == 3 && !locked && plane_moves == moves && reg == lit);      // nothing changes at the start
	uint64_t first = 0;
	for (int round = 0; round < 3; round++) {
		const uint64_t t = now_ns; blade_screen_planes(false); if (!round) first = now_ns - t; else CHECK(now_ns - t < 1000000);     // measured once
		CHECK(blade_planes_off && !(live[0x70180] >> 31) && !(live[0x70080] & 0x3f) && blade_supply_deep && blade_supply_got == 5);
		CHECK(live[0x70254] >> 31 && live[0x70154] >> 31);                                                      // the deepest level allowed
		g.write(0x7019c, blade_flip_told = 0x71000000 + 0x1000000 * (round & 1)); blade_supply_check();          // macOS goes on with its pictures
		CHECK(!(live[0x70180] >> 31)); blade_screen_planes(false); CHECK(blade_planes_dark == (uint32_t)round + 1);
		blade_screen_planes(true); CHECK(!blade_planes_off && !blade_supply_deep && live[0x70180] == 0x84000008 && live[0x70080] == 0x27);
		for (uint32_t a = 0x70100; a < 0x70280; a += 4) if (a != 0x70188 && a != 0x7019c) CHECK(live[a] == (lit_live.count(a) ? lit_live.at(a) : 0) || (a >= 0x70180 && a < 0x70200));
		blade_screen_planes(true);
	}
	CHECK(first > 100000000 && first < 1500000000 && !overlap);
	reg[0x70180] = 0x84000408; blade_screen_planes(false); CHECK(!blade_planes_off && !blade_supply_deep); reg[0x70180] = 0x84000008;     // an unknown picture: left alone
	blade_screen_planes(false); blade_screen_rest_ask(0); blade_screen_planes(true); CHECK(live[0x70180] == 0x84000008 && !blade_supply_deep);      // switched off in the dark
	blade_screen_planes(false); CHECK(!blade_planes_off);
	puts(wrong ? "WRONG" : "right"); return wrong != 0;
}

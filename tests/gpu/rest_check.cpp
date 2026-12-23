// The graphics part's sleep (rootprobe/gpu_rest.inc) on a pretend chip: it answers wake requests, forgets registers when told to, and stops the
// test when a register is touched while it sleeps.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#define GPU_MASKED_ON(b) ((uint32_t)(b) << 16 | (b))
#define GPU_MASKED_OFF(b) ((uint32_t)(b) << 16)
enum : uint32_t { GPU_BASE = 0x2000, GPU_VIDEO_BASE = 0x1c0000, GPU_VIDEO_WAKE = 0xa540, GPU_VIDEO_AWAKE = 0xd50 };
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
struct blade_gpu {
	std::map<uint32_t, uint32_t> r;
	bool deaf = false, stubborn = false, forgets = false;
	unsigned slept = 0;
	static uint32_t answer(uint32_t request) { return request == 0xa278 ? 0xd84 : request == 0xa188 ? 0x130044 : 0xd50; }
	static bool wake(uint32_t at) { return at == 0xa278 || at == 0xa188 || at == GPU_VIDEO_WAKE; }
	uint32_t owner(uint32_t at) {           // Linux' table for this chip, as far as used
		if (at >= 0x1c0000) return 0xd50;
		if (at >= 0x40000 || at < 0x2000 || wake(at)) return 0;
		return (at < 0x2700 || (at >= 0xb000 && at < 0xb400)) ? 0xd84 : 0x130044;
	}
	void awake(uint32_t at) { const uint32_t o = owner(at); if (o && !(r[o] & 1)) { printf("%#x touched while asleep\n", at); exit(1); } }
	uint32_t read(uint32_t at) { awake(at); return r[at]; }
	void write(uint32_t at, uint32_t v) {
		awake(at);
		if (!wake(at)) { r[at] = v; return; }
		const uint32_t mask = v >> 16, on = v & mask;
		uint32_t &a = r[answer(at)];
		if (deaf && (on & 1)) return;
		if (stubborn && (on & 1)) { r[1] |= at; return; }                    // misses it, until asked again the other way
		if (stubborn && (on & 0x8000)) a |= 1;
		a = (a & ~mask) | on;
		if ((mask & 1) && !on && at == 0xa278) { slept++; if (forgets) { r[0x4008] = r[0xb024] = r[0x2080] = 0; } }
	}
} blade_gpu_chip;
struct IOLock { int held = 0; };
static void IOLockLock(IOLock *l) { CHECK(!l->held++); }
static void IOLockUnlock(IOLock *l) { CHECK(!--l->held); }
static uint64_t clock_ns;
static void IODelay(unsigned us) { clock_ns += us * 1000; }
static uint64_t gpu_now() { return clock_ns += 100; }
static std::string said;
static void blade_say(const char *text, ...) { said += text; }
static volatile uint32_t *blade_gpu_video_reports;
static unsigned settings;
static void blade_gpu_settings() { settings++; blade_gpu_chip.write(0x4008, 0x37); blade_gpu_chip.write(0xb024, 0x100030); blade_gpu_chip.write(0x2080, 0x60001000); }
static void blade_gpu_video_settings() {}
#include "gpu_rest.inc"
static void fresh() {
	blade_gpu_chip = blade_gpu();
	auto &r = blade_gpu_chip.r;
	r[0xd84] = r[0x130044] = 1; r[0xd40] = 1; r[0xd48] = 0x7a000000;
	blade_gpu_settings();
	blade_rest_holds = 1; blade_rest_on = blade_rest_broken = false; blade_rest_asked = 0; blade_rest_naps = blade_rest_losses = 0; settings = 0; said.clear(); blade_gpu_video_reports = nullptr;
}
int main() {
	static IOLock lock; blade_rest_lock = &lock; auto &g = blade_gpu_chip; static uint32_t reports[64];
	fresh(); blade_gpu_hold(); blade_gpu_let_go(); CHECK(blade_rest_holds == 1 && !g.slept);                         // off: always awake
	blade_gpu_let_go(); CHECK(blade_rest_holds == 1 && !g.slept);                                                      // even one too many
	blade_rest_asked = 1; blade_rest_follow(); CHECK(blade_rest_on && g.r[0xa090] == 0x88040000 && g.r[0xa0b8] == 50000 && g.r[0xa09c] == 0x360055);
	blade_gpu_let_go(); CHECK(g.slept == 1 && g.r[0xa090] == 0x40000 && g.r[0xa094] == 0x40000 && !(g.r[0xd84] & 1) && !(g.r[0x130044] & 1));
	blade_gpu_hold(); blade_gpu_hold(); blade_gpu_let_go(); CHECK(g.slept == 1 && g.read(0x4008) == 0x37);            // two users: awake until the last
	blade_gpu_let_go(); CHECK(g.slept == 2 && !settings); blade_gpu_hold(); CHECK(g.r[0xa090] == 0x88040000);
	blade_rest_asked = 0; blade_rest_follow(); CHECK(!blade_rest_on && !g.r[0xa090] && !g.r[0xa094]); blade_gpu_let_go(); CHECK(g.r[0xd84] & 1);
	fresh(); g.r[0xd40] = 0; blade_rest_asked = 1; blade_rest_follow(); CHECK(!blade_rest_on && !blade_rest_asked);      // no save area: refused
	blade_rest_asked = 2; blade_rest_follow(); CHECK(blade_rest_on);                                                    // unless told
	fresh(); blade_rest_asked = 1; blade_rest_follow(); g.forgets = true;
	for (int i = 0; i < 3; i++) { CHECK(blade_rest_on); blade_gpu_let_go(); blade_gpu_hold(); CHECK(g.r[0x4008] == 0x37); }
	CHECK(settings == 3 && !blade_rest_on && blade_rest_broken); blade_rest_asked = 1; blade_rest_follow(); CHECK(!blade_rest_on); // three times: never again
	fresh(); blade_rest_asked = 1; blade_rest_follow(); blade_gpu_let_go(); g.stubborn = true; blade_gpu_hold(); CHECK(blade_rest_on && (g.r[0xd84] & 1)); // the second way of asking
	fresh(); blade_rest_asked = 1; blade_rest_follow(); blade_gpu_video_reports = reports; g.r[0xd50] = 1; blade_gpu_let_go(); CHECK(!(g.r[0xd50] & 1) && g.r[0x1c0054] == 10);
	blade_gpu_hold(); CHECK(g.r[0xd50] & 1);                                                                          // the video part goes along
	puts("right");
}

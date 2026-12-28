// rootprobe/flip.inc against a chip that is only memory: the laptop's screen shows macOS's own pictures, and nothing is let go while it is read.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
typedef uint32_t IOOptionBits;
enum { kIOReturnSuccess, kIODirectionInOut = 0, kIOMapWriteCombineCache = 0, kIOMemoryMapperNone = 0 };
static int wrong; static bool late;                     // late: the chip has not turned yet
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); wrong++; } } while (0)
static uint64_t pages[1u << 20], next_page = 0x100000000ULL; static std::map<uint32_t, uint32_t> reg; static uint32_t row_live;
struct blade_gpu { uint8_t *regs = (uint8_t *)1;
	uint32_t read(uint32_t at) { return reg[at]; }
	void write(uint32_t at, uint32_t v) { reg[at] = v; if (at == 0x7019c && !late) { reg[0x701ac] = v; row_live = reg[0x70188]; } }
	volatile uint64_t *table(uint32_t at) { return pages + (at >> 12); } } blade_gpu_chip;
static void turn() { late = false; reg[0x701ac] = reg[0x7019c]; row_live = reg[0x70188]; }
struct IOMemoryDescriptor { uint64_t size = 0, page = 0; int refs = 1, wired = 0; bool bad = false; int prepare() { wired++; return 0; } void complete() { wired--; } void retain() { refs++; }
	void release() { refs--; } uint64_t getLength() { return size; } uint64_t getPhysicalSegment(uint64_t o, void *, int) { return bad && o > 8192 ? 0 : page + o; } };
struct IOBufferMemoryDescriptor : IOMemoryDescriptor { static IOBufferMemoryDescriptor *inTaskWithOptions(int, IOOptionBits, size_t n, int) { auto *d = new IOBufferMemoryDescriptor; d->size = n; d->page = next_page; next_page += n + 4096; next_page &= ~4095ULL; return d; }
	void *getBytesNoCopy() { return this; } };
static int kernel_task; static struct { uint64_t physical; } gpu_scratch[1] = {{0x7000}};
static bool blade_planes_off; static uint32_t blade_planes_control;
static void OSSynchronizeIO() {} static void blade_supply_check() {} static void blade_supply_start(uint32_t) {} static void blade_say(const char *, ...) {}
static void PE_parse_boot_argn(const char *, void *, size_t) {}
static void (*blade_screen_deep_stop)(void); static bool blade_screen_no_sleep;
enum { BLADE_FLIP_CALLS = 7 };           // blade_gpu.inc
#include "../rootprobe/flip.inc"
int main() {
	reg[0x6001c] = 2399u << 16 | 1599; reg[0x70180] = 0x84000008; reg[0x70188] = 150;
	blade_flip_calls c = {}; CHECK(blade_flip_start(&c) && c.take && c.settled);
	blade_early_done = 1; CHECK((c.early() == 500000) == !blade_panel_direct); const unsigned asked = blade_panel_direct; blade_panel_direct = 1; CHECK(!c.early());
	blade_panel_direct = 0; CHECK(c.early() == 500000); blade_early_done = 700; CHECK(c.early() == 700000); blade_early_done = 9999; CHECK(c.early() == 5000000); blade_early_done = 0; CHECK(!c.early()); blade_panel_direct = asked;
	IOMemoryDescriptor m[6]; for (auto &d : m) { d.size = 9728ull * 1600 + 65536; d.page = next_page; next_page += 32u << 20; }
	CHECK(!c.take(&m[0], 0, 2400, 1600, 9728));                                             // off at the start
	CHECK(c.next()); c.show(); CHECK(reg[0x7019c] == FLIP_AT && row_live == 150);
	blade_panel_direct = 1;
	CHECK(!c.take(nullptr, 0, 2400, 1600, 9728) && !c.take(&m[0], 0, 3200, 2134, 12800) && !c.take(&m[0], 64, 2400, 1600, 9728) && !c.take(&m[0], 0, 2400, 1600, 9600 - 64) && !c.take(&m[0], 1 << 20, 2400, 1600, 9728));
	CHECK(c.take(&m[0], 4096, 2400, 1600, 9728) && c.settled() && reg[0x7019c] == TAKE_AT && row_live == 152);
	CHECK(pages[TAKE_AT >> 12] == (m[0].page + 4096) + 1 && pages[(TAKE_AT >> 12) + 9728 * 1600 / 4096] == 0x7001);
	late = true; CHECK(c.take(&m[1], 0, 2400, 1600, 9728) && !c.settled() && row_live == 152);
	for (int i = 2; i < 6; i++) CHECK(c.take(&m[i], 0, 2400, 1600, 9728));                  // never the one that is still shown
	CHECK(m[0].wired == 1 && m[0].refs == 2 && reg[0x701ac] == TAKE_AT && pages[TAKE_AT >> 12] == (m[0].page + 4096) + 1);
	turn(); CHECK(c.settled()); int held = 0; for (auto &d : m) held += d.wired; CHECK(held == 4);
	const uint32_t was = reg[0x7019c]; CHECK(c.take(&m[5], 0, 2400, 1600, 9728) && reg[0x7019c] == was);       // the same place again
	late = true; blade_panel_direct = 0; CHECK(!c.take(&m[4], 0, 2400, 1600, 9728));        // switched off while one is shown
	CHECK(c.next()); c.show(); CHECK(m[5].wired == 1 && !c.settled()); turn(); CHECK(row_live == 150);
	CHECK(c.next()); c.show(); for (auto &d : m) CHECK(d.wired == 0 && d.refs == 1);        // all given back
	for (uint32_t i = 0; i < TAKE_PLACES * (TAKE_STEP >> 12); i++) if (pages[(TAKE_AT >> 12) + i] != 0x7001) { CHECK(!"a page is left"); break; }
	blade_panel_direct = 1; m[2].bad = true; CHECK(!c.take(&m[2], 0, 2400, 1600, 9728) && m[2].wired == 0 && m[2].refs == 1 && reg[0x7019c] < TAKE_AT);
	CHECK(c.take(&m[0], 0, 2400, 1600, 9728)); blade_planes_off = true; CHECK(!c.take(&m[1], 0, 2400, 1600, 9728) && c.settled());
	blade_planes_control = 0x84000008; blade_screen_home(); CHECK(reg[0x7019c] == 0 && row_live == 150);      // the text of a crash is straight
	puts(wrong ? "WRONG" : "right"); return wrong != 0;
}

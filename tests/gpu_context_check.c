// The GPU context image, ring, lists and address space, read back the way the engine does.
#include "../rootprobe/gpu_context.h"
#include <assert.h>
#include <string.h>

static uint32_t commands(const uint32_t *list, uint32_t words, uint32_t *stores, uint32_t *blits, uint32_t *jumps)
{
	uint32_t at = 0;
	while (at < words) {
		uint32_t word = list[at], op = word >> 23 & 63;
		if (word >> 29 == 2) { assert((word >> 22 & 127) == 0x50 || (word >> 22 & 127) == 0x53); ++*blits; at += (word & 255) + 2; }
		else if (op < 0x10) at++;
		else { if (op == 0x20) { assert(word & 1u << 22); ++*stores; } if (op == 0x31) { assert(word & 1u << 8); ++*jumps; } at += (word & 63) + 2; }
	}
	return at;
}

static uint64_t walk(const struct gpu_space *s, uint64_t va)
{
	uint64_t table = s->physical;
	for (int shift = 39; shift >= 12; shift -= 9) {
		uint64_t entry = s->table[(table - s->physical) / 8 + (va >> shift & 511)];
		if ((entry & 3) != 3) return 0;
		table = entry & ~4095ull;
	}
	return table;
}

int main(void)
{
	static uint32_t image[CTX_WORDS], ring[1024];
	for (int render = 0; render < 2; render++) for (int jump = 0; jump < 2; jump++) {
		int engine = render ? GPU_RENDER : GPU_COPY;
		uint32_t base = render ? 0x2000 : 0x22000, tail = gpu_ring(ring, 0x60001000, 5, jump ? 0x140003000ull : 0, engine);
		assert(tail && !(tail & 63) && tail < 4096);
		gpu_context_image(image, base, 0x123456000, 0x60002000, 4096, tail, engine);
		uint32_t at = 0, seen = 0, want[][2] = {{0x244, CTX_CONTROL}, {0x34, CTX_HEAD}, {0x30, CTX_TAIL}, {0x38, CTX_START},
			{0x3c, CTX_RING_CTL}, {0x274, CTX_PML4_HIGH}, {0x270, CTX_PML4_LOW}};
		for (;;) {
			uint32_t word = image[at++];
			if (word == 0) continue;
			if (word >> 23 == 0x0a) break;
			assert(word >> 23 == 0x22 && (word & 0xff) % 2 == 1);
			for (uint32_t n = ((word & 0xff) + 1) / 2; n; n--, at += 2) {
				assert((image[at] & ~0xfffu) == base);
				for (int i = 0; i < 7; i++) if (image[at] - base == want[i][0]) { assert(at + 1 == want[i][1]); seen++; }
			}
		}
		assert(seen == 7 && at < 128 && (!render || image[66] == base + 0xc8));
		assert(image[CTX_TAIL] == tail && image[CTX_PML4_HIGH] == 1 && image[CTX_PML4_LOW] == 0x23456000);
		uint32_t stores = 0, blits = 0, jumps = 0;
		assert(commands(ring, tail / 4, &stores, &blits, &jumps) == tail / 4 && stores == 2 && !blits && jumps == (uint32_t)jump);
	}
	uint32_t list[32], n = gpu_copy(list, 0x144000000ull, 0x142000000ull, 10240, 2560, 1440), a = 0, b = 0, c = 0;
	assert(list[4] == 0x44000000 && list[5] == 1 && list[8] == 0x42000000 && list[9] == 1 && list[3] == (1440u << 16 | 2560));
	n += gpu_fill(list + n, 0x142000000ull, 10240, 40, 1304, 96, 1);
	assert(list[12] == (1304u << 16 | 40) && list[13] == (1400u << 16 | 136));
	assert(n == 17 && commands(list, n, &a, &b, &c) == n && b == 2 && !a && !c);

	// The three areas of the screen test, 14.1 MB twice, and nothing beside them.
	static uint64_t tables[32 * 512];
	struct gpu_space s = {tables, 0x200000000ull, 32, 0};
	for (uint64_t at = 0; at < 3600 * 4096; at += 4096)
		assert(gpu_map(&s, 0x142000000ull + at, 0x64800000 + at) && gpu_map(&s, 0x144000000ull + at, 0x300000000ull + 2 * at));
	assert(gpu_map(&s, 0x140003000ull, 0x7000) && s.used <= 32);
	for (uint64_t at = 0; at < 3600 * 4096; at += 4096)
		assert(walk(&s, 0x142000000ull + at) == 0x64800000 + at && walk(&s, 0x144000000ull + at) == 0x300000000ull + 2 * at);
	assert(walk(&s, 0x140003000ull) == 0x7000 && !walk(&s, 0x140004000ull) && !walk(&s, 0x142000000ull + 3600 * 4096) && !walk(&s, 0x64800000));
	memset(tables, 0, sizeof(tables));
	struct gpu_space small = {tables, 0x200000000ull, 3, 0};
	assert(!gpu_map(&small, 0x140000000ull, 0x1000));        // too few pages is refused, not overrun
	assert(gpu_descriptor(0x60008000, GPU_COPY, 1) == (3ull << 61 | 1ull << 37 | 0x6000811d));
	return 0;
}

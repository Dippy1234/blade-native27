// The commands around each list: whole, in order, and inside the space the driver keeps for them.
#include <cstdio>
#include <cstring>
#include <cstdint>
#include "../../rootprobe/gpu/engine.h"
static int failed;
#define CHECK(x) do { if (!(x)) { failed++; printf("FAILED line %d %s\n", __LINE__, #x); } } while (0)
int
main()
{
	for (int fresh = 0; fresh < 2; fresh++) {
		uint32_t w[GPU_RUN_MOST + 8];
		memset(w, 0xee, sizeof(w));
		const uint64_t fence = 0x123456789ab, list = 0x7ffff0001000;
		uint32_t n = gpu_run(w, list, 0x60000000, fence, fresh, 0x4), at = 0, seen = 0, stored = 0, lri = 0;
		CHECK(n <= GPU_RUN_MOST && !(n & 1) && w[n] == 0xeeeeeeee);
		while (at < n) {
			uint32_t type = w[at] >> 29, op = w[at] >> 23 & 63, words = type ? (w[at] & 0xff) + 2 : op < 0x10 ? 1 : (w[at] & 0xff) + 2;
			CHECK(type == 0 || type == 3);
			if (type == 0 && op == 0x22) lri += (words - 1) / 2;
			if (type == 0 && op == 0x31) { seen++; CHECK(!stored && w[at + 1] == (uint32_t)list && w[at + 2] == list >> 32); }
			if (type == 3 && w[at + 4] == (uint32_t)fence) { stored++; CHECK(seen == 1 && w[at + 2] == 0x60000000 && w[at + 5] == fence >> 32 && (w[at + 1] & 1u << 24)); }
			at += words;
		}
		CHECK(at == n && seen == 1 && stored == 1 && lri == (fresh ? 7u : 1u));
	}
	uint32_t last[64], own[32];
	gpu_cache_tables(last, own);
	CHECK(last[0] == 0 && last[1] == 0 && last[2] == 0x37 && last[61] == 0x37 && own[1] == 0x00100030 && own[0] == 0x00100010 && own[30] == 0x00300010);
	uint32_t image[CTX_WORDS];
	gpu_context_image(image, GPU_BASE, 0x123456000, 0x60118000, 16384, 0x80, GPU_RENDER);
	CHECK(image[CTX_TAIL] == 0x80 && image[CTX_START] == 0x60118000 && image[CTX_PML4_HIGH] == 1 && image[CTX_PML4_LOW] == 0x23456000);
	printf("%s\n", failed ? "engine check FAILED" : "engine check passed");
	return failed != 0;
}

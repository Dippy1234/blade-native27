// Who is refused graphics memory, and that the sums come back to nothing. The real drm_core.h, with stand-ins below it.
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../rootprobe/gpu/drm-uapi/drm.h"
#include "../../rootprobe/gpu/drm-uapi/xe_drm.h"
struct gpu_facts { uint64_t memory, subslices, units; uint32_t device, revision, clock, video; };
struct gpu_pages { uint64_t size; };
static uint32_t video;
static int made_video, made_render;
static uint64_t next = 0x100000;
static void gpu_lock() {}
static void gpu_unlock() {}
static void gpu_wake() {}
static void gpu_flush(void *, size_t) {}
static void *gpu_alloc(size_t n) { return calloc(1, n); }
static void gpu_free(void *p, size_t) { free(p); }
static int gpu_in(void *to, uint64_t from, size_t n) { memcpy(to, (void *)from, n); return 0; }
static int gpu_out(const void *from, uint64_t to, size_t n) { memcpy((void *)to, from, n); return 0; }
static uint64_t gpu_now() { return 0; }
static int gpu_sleep(int64_t) { return ETIME; }
static uint64_t *gpu_table_page(uint64_t *physical) { *physical = next += 4096; return (uint64_t *)calloc(512, 8); }
static bool empty;
static gpu_pages *gpu_pages_make(uint64_t n) { return empty ? nullptr : new gpu_pages{n}; }
static gpu_pages *gpu_pages_user(void *, uint64_t, uint64_t) { return nullptr; }
static uint64_t gpu_pages_physical(gpu_pages *, uint64_t) { return 0; }
static void gpu_pages_free(gpu_pages *p) { delete p; }
static void gpu_facts(gpu_facts *f) { memset(f, 0, sizeof(*f)); f->memory = 6144ull << 20; f->video = video; }
static void gpu_cycles(uint64_t *a, uint64_t *b, uint64_t *c) { *a = *b = *c = 0; }
struct gpu_queue;
static int gpu_queue_make(gpu_queue *, uint64_t);
static void gpu_queue_free(gpu_queue *) {}
#include "../../rootprobe/gpu/drm_core.h"
static int gpu_queue_make(gpu_queue *q, uint64_t) { (q->video ? made_video : made_render)++; return 0; }
static int failed;
#define CHECK(x) do { if (!(x)) { failed++; printf("FAILED line %d %s\n", __LINE__, #x); } } while (0)
static const uint64_t M = 1 << 20;
static uint32_t given;
static int
take(gpu_client &c, uint64_t mb)
{
	drm_xe_gem_create a = {};
	a.size = mb * M;
	a.placement = 1;
	a.cpu_caching = DRM_XE_GEM_CPU_CACHING_WB;
	const int e = gpu_call(&c, DRM_IOCTL_XE_GEM_CREATE & 0xff, (uint64_t)&a);
	given = a.handle;
	return e;
}
static int back(gpu_client &c, uint32_t h) { drm_gem_close a = {}; a.handle = h; return gpu_call(&c, DRM_IOCTL_GEM_CLOSE & 0xff, (uint64_t)&a); }
int
main()
{
	gpu_client desk = {}, one = {}, two = {};
	desk.screen = true; one.pid = 11; two.pid = 22;
	CHECK(take(desk, 1200) == 0 && gpu_screen_total == 1200 * M && gpu_total == 1200 * M);
	const uint32_t first = given;
	CHECK(take(one, 3000) == 0 && take(one, 72) == 0);
	const uint32_t last = given;
	CHECK(take(one, 1) == ENOMEM && gpu_refused.count == 1 && gpu_refused.pid == 11 && gpu_refused.held == 3072 * M);
	CHECK(take(two, 1872) == 0);                                        // now 6144 together
	CHECK(take(two, 1) == ENOMEM && gpu_refused.pid == 22);
	CHECK(take(desk, 800) == 0 && take(desk, 224) == 0 && gpu_screen_total == 2224 * M);     // the desktop still gets its own
	CHECK(take(desk, 1) == ENOMEM && gpu_total == 7168 * M);
	CHECK(back(one, last) == 0); gpu_collect();
	CHECK(gpu_total == 7096 * M && take(one, 1) == ENOMEM);             // the desktop is past the limit: the others wait
	CHECK(back(desk, first) == 0); gpu_collect();
	CHECK(gpu_screen_total == 1024 * M && take(one, 72) == 0);
	empty = true;                                                       // no memory in the computer: nothing is counted
	const uint64_t all = gpu_total, screen = gpu_screen_total;
	CHECK(back(two, 1) == 0); gpu_collect();
	CHECK(take(two, 5) == ENOMEM && take(desk, 5) == ENOMEM && gpu_total == all - 1872 * M && gpu_screen_total == screen);
	gpu_client_end(&one); gpu_client_end(&two); gpu_client_end(&desk); gpu_collect();
	CHECK(gpu_total == 0 && gpu_screen_total == 0);
	printf("%s\n", failed ? "memory share FAILED" : "memory share passed");
	return failed != 0;
}

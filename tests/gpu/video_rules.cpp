// Who gets a queue on the video engine, and what the list of engines says. The real drm_core.h, with stand-ins below it.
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
static gpu_pages *gpu_pages_make(uint64_t) { return nullptr; }
static gpu_pages *gpu_pages_user(void *, uint64_t, uint64_t) { return nullptr; }
static uint64_t gpu_pages_physical(gpu_pages *, uint64_t) { return 0; }
static void gpu_pages_free(gpu_pages *) {}
static void gpu_facts(gpu_facts *f) { memset(f, 0, sizeof(*f)); f->memory = 1 << 30; f->video = video; }
static void gpu_cycles(uint64_t *a, uint64_t *b, uint64_t *c) { *a = *b = *c = 0; }
struct gpu_queue;
static int gpu_queue_make(gpu_queue *, uint64_t);
static void gpu_queue_free(gpu_queue *) {}
#include "../../rootprobe/gpu/drm_core.h"
static int gpu_queue_make(gpu_queue *q, uint64_t) { (q->video ? made_video : made_render)++; return 0; }
static int failed;
#define CHECK(x) do { if (!(x)) { failed++; printf("FAILED line %d %s\n", __LINE__, #x); } } while (0)
int
main()
{
	gpu_client c = {};
	drm_xe_vm_create v = {};
	CHECK(gpu_call(&c, DRM_IOCTL_XE_VM_CREATE & 0xff, (uint64_t)&v) == 0 && v.vm_id);
	auto queue = [&](uint16_t kind, uint16_t instance) {
		drm_xe_engine_class_instance place = {kind, instance, 0, 0};
		drm_xe_exec_queue_create a = {};
		a.width = a.num_placements = 1;
		a.vm_id = v.vm_id;
		a.instances = (uint64_t)&place;
		return gpu_call(&c, DRM_IOCTL_XE_EXEC_QUEUE_CREATE & 0xff, (uint64_t)&a);
	};
	for (video = 0; video < 3; video++) {
		drm_xe_device_query q = {};
		struct { uint32_t n, pad; drm_xe_engine e[2]; } out = {};
		q.query = DRM_XE_DEVICE_QUERY_ENGINES;
		CHECK(gpu_call(&c, DRM_IOCTL_XE_DEVICE_QUERY & 0xff, (uint64_t)&q) == 0);
		CHECK(q.size == 8 + sizeof(drm_xe_engine) * (video > 1 ? 2 : 1));
		q.data = (uint64_t)&out;
		CHECK(gpu_call(&c, DRM_IOCTL_XE_DEVICE_QUERY & 0xff, (uint64_t)&q) == 0);
		CHECK(out.n == (video > 1 ? 2u : 1u) && out.e[0].instance.engine_class == DRM_XE_ENGINE_CLASS_RENDER);
		CHECK(out.e[1].instance.engine_class == (video > 1 ? DRM_XE_ENGINE_CLASS_VIDEO_DECODE : 0));
		made_video = made_render = 0;
		CHECK(queue(DRM_XE_ENGINE_CLASS_RENDER, 0) == 0 && made_render == 1 && !made_video);
		CHECK(queue(DRM_XE_ENGINE_CLASS_VIDEO_DECODE, 0) == (video ? 0 : EINVAL) && made_video == (video ? 1 : 0));
		CHECK(queue(DRM_XE_ENGINE_CLASS_VIDEO_DECODE, 1) == EINVAL && queue(DRM_XE_ENGINE_CLASS_COPY, 0) == EINVAL);
		CHECK(queue(DRM_XE_ENGINE_CLASS_VM_BIND, 0) == 0 && made_render == 1);
	}
	printf("%s\n", failed ? "video rules FAILED" : "video rules passed");
	return failed != 0;
}

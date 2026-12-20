// The parts Mesa does not reach by itself: holes in ranges, memory kept while a list runs, timelines, wrong arguments.
#define RIG_NO_MAIN 1
#include "rig.cpp"
#include <thread>
static int failed;
#define CHECK(x) do { if (!(x)) { failed++; printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
static int call(int fd, unsigned long request, void *arg) { return ioctl(fd, request, arg) ? errno : 0; }
static uint32_t object(int fd, uint64_t size) { drm_xe_gem_create a{}; a.size = size; a.placement = 1; a.cpu_caching = 1; CHECK(!call(fd, DRM_IOCTL_XE_GEM_CREATE, &a)); return a.handle; }
static uint32_t syncobj(int fd, uint32_t flags = 0) { drm_syncobj_create a{}; a.flags = flags; CHECK(!call(fd, DRM_IOCTL_SYNCOBJ_CREATE, &a)); return a.handle; }
static int bind(int fd, uint32_t vm, uint32_t op, uint32_t obj, uint64_t offset, uint64_t at, uint64_t size, uint32_t flags = 0)
{
	drm_xe_vm_bind a{}; a.vm_id = vm; a.num_binds = 1; a.bind.op = op; a.bind.obj = obj; a.bind.obj_offset = offset; a.bind.addr = at; a.bind.range = size; a.bind.flags = flags;
	return call(fd, DRM_IOCTL_XE_VM_BIND, &a);
}
static int wait(int fd, uint32_t h, uint64_t point, int64_t ns, uint32_t flags = 0)
{
	drm_syncobj_timeline_wait a{}; a.handles = (uintptr_t)&h; a.points = (uintptr_t)&point; a.count_handles = 1; a.flags = flags;
	a.timeout_nsec = ns == INT64_MAX ? ns : (int64_t)gpu_now() + ns; return call(fd, DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT, &a);
}
static uint64_t value(int fd, uint32_t h, uint32_t flags = 0) { uint64_t v = 99; drm_syncobj_timeline_array a{}; a.handles = (uintptr_t)&h; a.points = (uintptr_t)&v; a.count_handles = 1; a.flags = flags; CHECK(!call(fd, DRM_IOCTL_SYNCOBJ_QUERY, &a)); return v; }
int
main()
{
	setenv("RIG_HANG", "1", 1);             // each list takes 20 ms and then counts as hung
	int fd = open(NODE, O_RDWR);
	drm_xe_vm_create v{}; v.flags = DRM_XE_VM_CREATE_FLAG_SCRATCH_PAGE;
	CHECK(!call(fd, DRM_IOCTL_XE_VM_CREATE, &v));
	uint32_t vm = v.vm_id, big = object(fd, 16 << 12), small = object(fd, 4096);
	gpu_vm *space = (gpu_vm *)gpu_find(clients[fd], vm, GPU_SPACE_OF);
	uint64_t base = 0x7ffffe000;            // crosses a 2 MB and a 32 GB line
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, big, 0, base, 16 << 12));
	gpu_object *o = (gpu_object *)gpu_find(clients[fd], big, GPU_OBJECT);
	auto page = [&](int i) { return (uint8_t *)walk(space->top->physical, base + i * 4096); };
	for (int i = 0; i < 16; i++) CHECK(page(i) == o->pages->at + i * 4096);
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_UNMAP, 0, 0, base + 5 * 4096, 2 * 4096));          // a hole
	CHECK(space->count == 2 && o->refs == 3 && !page(5) && !page(6) && page(4) == o->pages->at + 4 * 4096 && page(7) == o->pages->at + 7 * 4096);
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, small, 0, base + 8 * 4096, 4096));               // over the middle of the right part
	CHECK(space->count == 4 && page(8) != o->pages->at + 8 * 4096 && page(9) == o->pages->at + 9 * 4096);
	CHECK(space->binding[3].offset == 9 * 4096);
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, 0, 0, base + 3 * 4096, 3 * 4096, DRM_XE_VM_BIND_FLAG_NULL));
	CHECK(!page(3) && page(2) == o->pages->at + 2 * 4096);
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_UNMAP_ALL, big, 0, 0, 0));
	CHECK(o->refs == 1 && space->count == 2);
	CHECK(bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, big, 4096, base, 16 << 12) == EINVAL);           // past the end
	CHECK(bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, big, 0, (1ull << 48) - 4096, 8192) == EINVAL);
	CHECK(bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, big, 0, ~4095ull, 8192) == EINVAL);
	CHECK(bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, big, ~4095ull, base, 8192) == EINVAL);
	CHECK(bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, 77777, 0, base, 4096) == ENOENT && bind(fd, big, DRM_XE_VM_BIND_OP_UNMAP, 0, 0, base, 4096) == ENOENT);

	drm_xe_engine_class_instance place{};
	drm_xe_exec_queue_create q{}; q.width = 1; q.num_placements = 1; q.vm_id = vm; q.instances = (uintptr_t)&place;
	CHECK(!call(fd, DRM_IOCTL_XE_EXEC_QUEUE_CREATE, &q));
	place.engine_class = DRM_XE_ENGINE_CLASS_COPY;
	CHECK(call(fd, DRM_IOCTL_XE_EXEC_QUEUE_CREATE, &q) == EINVAL);
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_MAP, small, 0, 0x10000, 4096));
	*(uint32_t *)((gpu_object *)gpu_find(clients[fd], small, GPU_OBJECT))->pages->at = 0x0a << 23;

	uint32_t line = syncobj(fd), plain = syncobj(fd);
	CHECK(wait(fd, plain, 0, 0) == EINVAL);                                                 // nobody promised it
	CHECK(wait(fd, plain, 0, 1000000, DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT) == ETIME);
	drm_xe_sync s[2]{}; s[0].type = DRM_XE_SYNC_TYPE_TIMELINE_SYNCOBJ; s[0].flags = 1; s[0].handle = line; s[0].timeline_value = 5; s[1].flags = 1; s[1].handle = plain;
	drm_xe_exec e{}; e.exec_queue_id = q.exec_queue_id; e.num_syncs = 2; e.syncs = (uintptr_t)s; e.address = 0x10000; e.num_batch_buffer = 1;
	CHECK(!call(fd, DRM_IOCTL_XE_EXEC, &e));
	CHECK(value(fd, line) == 0 && value(fd, line, DRM_SYNCOBJ_QUERY_FLAGS_LAST_SUBMITTED) == 5);
	CHECK(wait(fd, line, 5, 0) == ETIME && wait(fd, line, 6, INT64_MAX) == EINVAL);
	CHECK(!wait(fd, line, 5, 0, DRM_SYNCOBJ_WAIT_FLAGS_WAIT_AVAILABLE));
	uint64_t before = memory.size();                // memory under a running list stays
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_UNMAP, 0, 0, 0x10000, 4096));
	CHECK(!bind(fd, vm, DRM_XE_VM_BIND_OP_UNMAP_ALL, small, 0, 0, 0));
	drm_gem_close g{}; g.handle = small;
	CHECK(!call(fd, DRM_IOCTL_GEM_CLOSE, &g) && call(fd, DRM_IOCTL_GEM_CLOSE, &g) == ENOENT);
	CHECK(memory.size() == before);
	CHECK(!wait(fd, line, 5, INT64_MAX) && value(fd, line) == 5 && !wait(fd, plain, 0, 0));
	CHECK(memory.size() == before - 1);
	drm_xe_exec_queue_get_property ban{}; ban.exec_queue_id = q.exec_queue_id;
	CHECK(!call(fd, DRM_IOCTL_XE_EXEC_QUEUE_GET_PROPERTY, &ban) && ban.value == 1);
	CHECK(call(fd, DRM_IOCTL_XE_EXEC, &e) == ECANCELED);

	std::thread later([&] { usleep(20000); uint64_t p = 9; drm_syncobj_timeline_array a{}; a.handles = (uintptr_t)&line; a.points = (uintptr_t)&p; a.count_handles = 1; call(fd, DRM_IOCTL_SYNCOBJ_TIMELINE_SIGNAL, &a); });
	CHECK(!wait(fd, line, 8, INT64_MAX, DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT));            // promised only while waiting
	later.join();
	CHECK(value(fd, line) == 9);
	drm_syncobj_array r{}; r.handles = (uintptr_t)&line; r.count_handles = 1;
	CHECK(!call(fd, DRM_IOCTL_SYNCOBJ_RESET, &r) && value(fd, line) == 0);
	r.count_handles = 0xffffffff;
	CHECK(call(fd, DRM_IOCTL_SYNCOBJ_RESET, &r) == EINVAL);
	CHECK(call(fd, 0x64ff, &r) == ENOTTY);
	// The program ends with everything open and a list waiting.
	place.engine_class = 0;
	CHECK(!call(fd, DRM_IOCTL_XE_EXEC_QUEUE_CREATE, &q));
	e.exec_queue_id = q.exec_queue_id; e.num_syncs = 0;
	for (int i = 0; i < 5; i++) CHECK(!call(fd, DRM_IOCTL_XE_EXEC, &e));
	close(fd);
	gpu_lock();
	while (gpu_done < gpu_last) gpu_sleep(INT64_MAX);
	CHECK(gpu_total == 0 && memory.empty() && !gpu_retired_first && allocations == 0);
	gpu_unlock();
	printf("%s\n", failed ? "core check FAILED" : "core check passed");
	return failed != 0;
}

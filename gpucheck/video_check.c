/* Does the video engine run? One list on it: write a number, copy it, stop. No decoding, nothing on the screen.
 * Run by the owner only: it wakes a part of the chip that nothing has used before on this system. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <sys/mman.h>
#include "bladedrm_compat.h"
#include "xf86drm.h"
#include "drm-uapi/xe_drm.h"
#define TRY(what, call) do { if ((call) != 0) { perror("video-check: FAIL: " what); return 1; } } while (0)
int
main(void)
{
	const uint64_t place = 0x10000000;
	int fd = open("/dev/dri/renderD128", O_RDWR);
	if (fd < 0) { perror("video-check: FAIL: graphics driver"); return 1; }
	struct drm_xe_vm_create vm = {.flags = DRM_XE_VM_CREATE_FLAG_SCRATCH_PAGE};
	TRY("address space", drmIoctl(fd, DRM_IOCTL_XE_VM_CREATE, &vm));
	uint32_t *at;
	if (posix_memalign((void **)&at, 16384, 16384)) return 1;
	memset(at, 0, 16384);
	struct drm_syncobj_create so = {0};
	TRY("sync", drmIoctl(fd, DRM_IOCTL_SYNCOBJ_CREATE, &so));
	struct drm_xe_vm_bind b = {.vm_id = vm.vm_id, .num_binds = 1};
	b.bind.range = 16384; b.bind.addr = place; b.bind.userptr = (uintptr_t)at; b.bind.op = DRM_XE_VM_BIND_OP_MAP_USERPTR;
	TRY("memory", drmIoctl(fd, DRM_IOCTL_XE_VM_BIND, &b));
	struct drm_xe_engine_class_instance e = {.engine_class = DRM_XE_ENGINE_CLASS_VIDEO_DECODE};
	struct drm_xe_exec_queue_create q = {.width = 1, .num_placements = 1, .vm_id = vm.vm_id, .instances = (uintptr_t)&e};
	puts("video-check: next, wake the video engine"); fflush(stdout);
	TRY("video engine", drmIoctl(fd, DRM_IOCTL_XE_EXEC_QUEUE_CREATE, &q));
	int bad = 0;
	for (uint32_t round = 1; round <= 20 && !bad; round++) {
		const uint32_t value = 0xb1ade000 + round;
		uint32_t n = 0;
		at[n++] = 0x20u << 23 | 2;                                      /* store a number */
		at[n++] = (uint32_t)place + 8192; at[n++] = 0; at[n++] = value;
		at[n++] = 0x26u << 23 | 1u << 14 | 2;                           /* and once more when the engine is idle */
		at[n++] = (uint32_t)place + 8192 + 64; at[n++] = 0; at[n++] = ~value;
		at[n++] = 0x0au << 23; at[n++] = 0;
		struct drm_xe_sync s = {.type = DRM_XE_SYNC_TYPE_SYNCOBJ, .flags = DRM_XE_SYNC_FLAG_SIGNAL, .handle = so.handle};
		struct drm_xe_exec x = {.exec_queue_id = q.exec_queue_id, .num_syncs = 1, .syncs = (uintptr_t)&s, .address = place, .num_batch_buffer = 1};
		struct timespec a, z;
		clock_gettime(CLOCK_MONOTONIC, &a);
		TRY("send the list", drmIoctl(fd, DRM_IOCTL_XE_EXEC, &x));
		struct drm_syncobj_wait w = {.handles = (uintptr_t)&so.handle, .count_handles = 1, .timeout_nsec = a.tv_sec * 1000000000ll + 10000000000ll};
		TRY("wait for the list", drmIoctl(fd, DRM_IOCTL_SYNCOBJ_WAIT, &w));
		clock_gettime(CLOCK_MONOTONIC, &z);
		volatile uint32_t *seen = at + 2048;
		bad = seen[0] != value || seen[16] != ~value;
		if (bad || round <= 2 || round == 20)
			printf("video-check: list %u: %#x %#x, %ld us: %s\n", round, seen[0], seen[16],
			    (long)((z.tv_sec - a.tv_sec) * 1000000 + (z.tv_nsec - a.tv_nsec) / 1000), bad ? "WRONG" : "right");
	}
	puts(bad ? "video-check: FAIL" : "video-check: PASS, the video engine runs our lists");
	close(fd);
	return bad;
}

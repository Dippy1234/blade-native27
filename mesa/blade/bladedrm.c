/* SPDX-License-Identifier: MIT */
/*
 * libdrm for Mesa's Intel driver on the Blade: a call is (number, pointer), handed to the kernel's BladeGPU service, which
 * reads and writes the caller's memory itself, as Linux does. One connection per open of the node.
 */
#include "bladedrm_compat.h"
/* The build puts that file in front of every file, this one too; here the names mean the system's own. */
#undef open
#undef close
#undef mmap
#undef munmap
#undef ioctl
#undef stat
#include "xf86drm.h"
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "drm-uapi/xe_drm.h"
#include <IOKit/IOKitLib.h>

#define NODE "/dev/dri/renderD128"
enum { MOST = 65536 };          /* a browser has more than 1024 files open; untouched pages of the table cost nothing */
static io_connect_t connection[MOST];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void forget(io_connect_t c, uint32_t object);

static io_connect_t
find(int fd)
{
	io_connect_t c = IO_OBJECT_NULL;
	if (fd >= 0 && fd < MOST) {
		pthread_mutex_lock(&lock);
		c = connection[fd];
		pthread_mutex_unlock(&lock);
	}
	return c;
}

/* A sandboxed program may only open the Metal service (metal/kext); that is there once the GPU has been checked. */
static io_service_t
service_there(uint32_t *type)
{
	io_service_t it = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeMetalAccelerator"));
	*type = it ? 0x584e4452 : 0;    /* 'XNDR' */
	return it ? it : IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeGPU"));
}

int
bladedrm_open(const char *path, int flags, ...)
{
	if (!path || strcmp(path, NODE) != 0) {
		va_list list;
		va_start(list, flags);
		int mode = (flags & O_CREAT) ? va_arg(list, int) : 0;
		va_end(list);
		return open(path, flags, mode);
	}
	uint32_t type;
	io_service_t service = service_there(&type);
	io_connect_t c = IO_OBJECT_NULL;
	if (!service) {
		errno = ENOENT;
		return -1;
	}
	kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &c);
	IOObjectRelease(service);
	if (kr != KERN_SUCCESS) {
		errno = EACCES;
		return -1;
	}
	/* A real descriptor, so that numbers cannot clash. */
	int fd = open("/dev/null", O_RDWR | O_CLOEXEC);
	if (fd < 0 || fd >= MOST) {
		if (fd >= 0) {
			close(fd);
		}
		IOServiceClose(c);
		errno = EMFILE;
		return -1;
	}
	pthread_mutex_lock(&lock);
	connection[fd] = c;
	pthread_mutex_unlock(&lock);
	return fd;
}

int
bladedrm_close(int fd)
{
	io_connect_t c = find(fd);
	if (c) {
		pthread_mutex_lock(&lock);
		connection[fd] = IO_OBJECT_NULL;
		pthread_mutex_unlock(&lock);
		forget(c, 0);
		IOServiceClose(c);
	}
	return close(fd);
}

/* The kernel keeps no clock of ours: a time to wait until becomes nanoseconds from now. */
static int64_t
left(int64_t until)
{
	struct timespec t;
	if (until == INT64_MAX) {
		return until;
	}
	clock_gettime(CLOCK_MONOTONIC, &t);
	int64_t now = t.tv_sec * 1000000000ll + t.tv_nsec;
	return until > now ? until - now : 0;
}

int
drmIoctl(int fd, unsigned long request, void *arg)
{
	int64_t *timeout = request == DRM_IOCTL_SYNCOBJ_WAIT ? (int64_t *)&((struct drm_syncobj_wait *)arg)->timeout_nsec :
	    request == DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT ? (int64_t *)&((struct drm_syncobj_timeline_wait *)arg)->timeout_nsec : NULL;
	const int64_t until = timeout ? *timeout : 0;
	io_connect_t c = find(fd);
	uint64_t in[2] = { request & 0xff, (uintptr_t)arg }, out[1] = { 0 };
	if (!c) {
		errno = EBADF;
		return -1;
	}
	if (request == DRM_IOCTL_GEM_CLOSE && ((struct drm_gem_close *)arg)->handle) {
		forget(c, ((struct drm_gem_close *)arg)->handle);
	}
	do {
		uint32_t n = 1;
		if (timeout) {
			*timeout = left(until);
		}
		kern_return_t kr = IOConnectCallScalarMethod(c, 0, in, 2, out, &n);
		if (kr != KERN_SUCCESS) {
			out[0] = kr == kIOReturnUnsupported ? ENOTTY : EIO;
		}
	} while (out[0] == EINTR || out[0] == EAGAIN);
	if (timeout) {
		*timeout = until;
	}
	/* asked for the size only: no place to write to */
	if (!out[0] && request == DRM_IOCTL_XE_DEVICE_QUERY && ((struct drm_xe_device_query *)arg)->query == DRM_XE_DEVICE_QUERY_ENGINE_CYCLES &&
	    ((struct drm_xe_device_query *)arg)->data) {
		struct drm_xe_query_engine_cycles *cycles = (void *)(uintptr_t)((struct drm_xe_device_query *)arg)->data;
		struct timespec t;
		clock_gettime(cycles->clockid, &t);     /* the caller's clock */
		cycles->cpu_timestamp = t.tv_sec * 1000000000ull + t.tv_nsec;
	}
	if (out[0]) {
		errno = (int)out[0];
		return -1;
	}
	return 0;
}

struct map { struct map *next; mach_vm_address_t at; mach_vm_size_t size; io_connect_t c; uint32_t object; };
static struct map *maps;

/*
 * macOS answers a second mapping of the same memory with the first one's address, and one release ends both. Mesa maps
 * an object several times, and releases parts of what it mapped. So: one whole mapping for each object, which stays
 * until the object (or the connection) is closed; releasing it earlier does nothing.
 * The offset is the object's number in pages, from the call that asks for it.
 */
void *
bladedrm_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
	io_connect_t c = fd >= 0 ? find(fd) : IO_OBJECT_NULL;
	if (!c) {
		return mmap(addr, len, prot, flags, fd, off);
	}
	if (flags & MAP_FIXED) {        /* only for VK_EXT_map_memory_placed */
		errno = ENOTSUP;
		return MAP_FAILED;
	}
	const uint32_t object = (uint32_t)(off >> 12);
	void *result = MAP_FAILED;
	pthread_mutex_lock(&lock);
	struct map *m = maps;
	while (m && !(m->c == c && m->object == object)) {
		m = m->next;
	}
	if (!m && (m = calloc(1, sizeof(*m)))) {
		m->c = c;
		m->object = object;
		if (IOConnectMapMemory64(c, object, mach_task_self(), &m->at, &m->size, kIOMapAnywhere) == KERN_SUCCESS) {
			m->next = maps;
			maps = m;
		} else {
			free(m);
			m = NULL;
		}
	}
	if (m && len <= m->size) {
		result = (void *)(uintptr_t)m->at;
	}
	pthread_mutex_unlock(&lock);
	if (result == MAP_FAILED) {
		errno = ENOMEM;
	}
	return result;
}

/* End the mappings of one object, or with object 0 (never a handle) of the whole connection. */
static void
forget(io_connect_t c, uint32_t object)
{
	pthread_mutex_lock(&lock);
	for (struct map **p = &maps; *p;) {
		struct map *m = *p;
		if (m->c == c && (!object || m->object == object)) {
			*p = m->next;
			IOConnectUnmapMemory64(c, m->object, mach_task_self(), m->at);
			free(m);
		} else {
			p = &m->next;
		}
	}
	pthread_mutex_unlock(&lock);
}

int
bladedrm_munmap(void *addr, size_t len)
{
	const uintptr_t at = (uintptr_t)addr;
	pthread_mutex_lock(&lock);
	struct map *m = maps;
	while (m && !(at >= m->at && at < m->at + m->size)) {
		m = m->next;
	}
	pthread_mutex_unlock(&lock);
	return m ? 0 : munmap(addr, len);
}

int
bladedrm_stat(const char *path, struct stat *st)
{
	if (!path) {                    /* the node that owns a screen: there is none */
		errno = ENOENT;
		return -1;
	}
	if (strcmp(path, NODE) != 0) {
		return stat(path, st);
	}
	memset(st, 0, sizeof(*st));
	st->st_mode = S_IFCHR | 0666;
	st->st_rdev = makedev(226, 128);
	return 0;
}

int
drmGetDevices2(uint32_t flags, drmDevicePtr devices[], int most)
{
	(void)flags;
	uint32_t type;
	io_service_t service = service_there(&type);
	if (!service) {
		return 0;
	}
	IOObjectRelease(service);
	if (!devices || most < 1) {
		return 1;
	}
	struct whole { drmDevice d; char *nodes[DRM_NODE_MAX]; char path[32]; drmPciBusInfo bus; drmPciDeviceInfo info; } *w = calloc(1, sizeof(*w));
	if (!w) {
		return -ENOMEM;
	}
	strcpy(w->path, NODE);
	w->nodes[DRM_NODE_RENDER] = w->path;
	w->bus = (drmPciBusInfo) { 0, 0, 2, 0 };
	w->info = (drmPciDeviceInfo) { 0x8086, 0x9a60, 0x1a58, 0, 1 };
	w->d.nodes = w->nodes;
	w->d.available_nodes = 1 << DRM_NODE_RENDER;
	w->d.bustype = DRM_BUS_PCI;
	w->d.businfo.pci = &w->bus;
	w->d.deviceinfo.pci = &w->info;
	devices[0] = &w->d;
	return 1;
}

int
drmGetDevice2(int fd, uint32_t flags, drmDevicePtr *device)
{
	if (!find(fd)) {
		return -EBADF;
	}
	int n = drmGetDevices2(flags, device, 1);
	return n == 1 ? 0 : n < 0 ? n : -ENODEV;
}

/* There is one. */
int
drmDevicesEqual(drmDevicePtr a, drmDevicePtr b)
{
	return a && b;
}

void
drmFreeDevice(drmDevicePtr *device)
{
	free(*device);
	*device = NULL;
}

void
drmFreeDevices(drmDevicePtr devices[], int count)
{
	for (int i = 0; i < count; i++) {
		drmFreeDevice(&devices[i]);
	}
}

drmVersionPtr
drmGetVersion(int fd)
{
	if (!find(fd)) {
		return NULL;
	}
	drmVersionPtr v = calloc(1, sizeof(*v));
	if (v) {
		v->version_major = 1;
		v->version_minor = 1;
		v->name = strdup("xe");
		v->name_len = 2;
		v->date = strdup("0");
		v->date_len = 1;
		v->desc = strdup("Blade Native 27");
		v->desc_len = 15;
	}
	return v;
}

void
drmFreeVersion(drmVersionPtr v)
{
	if (v) {
		free(v->name);
		free(v->date);
		free(v->desc);
		free(v);
	}
}

int
drmGetCap(int fd, uint64_t capability, uint64_t *value)
{
	struct drm_get_cap cap = { .capability = capability };
	int ret = drmIoctl(fd, DRM_IOCTL_GET_CAP, &cap);
	if (ret == 0) {
		*value = cap.value;
	}
	return ret;
}

int
drmSyncobjCreate(int fd, uint32_t flags, uint32_t *handle)
{
	struct drm_syncobj_create a = { .flags = flags };
	int ret = drmIoctl(fd, DRM_IOCTL_SYNCOBJ_CREATE, &a);
	*handle = a.handle;
	return ret;
}

int
drmSyncobjDestroy(int fd, uint32_t handle)
{
	struct drm_syncobj_destroy a = { .handle = handle };
	return drmIoctl(fd, DRM_IOCTL_SYNCOBJ_DESTROY, &a);
}

/* Sharing between programs is not offered. */
static int none(void) { errno = ENOSYS; return -1; }
int drmSyncobjHandleToFD(int fd, uint32_t handle, int *obj_fd) { (void)fd; (void)handle; (void)obj_fd; return none(); }
int drmSyncobjFDToHandle(int fd, int obj_fd, uint32_t *handle) { (void)fd; (void)obj_fd; (void)handle; return none(); }
int drmSyncobjImportSyncFile(int fd, uint32_t handle, int file) { (void)fd; (void)handle; (void)file; return none(); }
int drmSyncobjExportSyncFile(int fd, uint32_t handle, int *file) { (void)fd; (void)handle; (void)file; return none(); }

int
drmSyncobjWait(int fd, uint32_t *handles, unsigned n, int64_t timeout, unsigned flags, uint32_t *first)
{
	struct drm_syncobj_wait a = { .handles = (uintptr_t)handles, .timeout_nsec = timeout, .count_handles = n, .flags = flags };
	int ret = drmIoctl(fd, DRM_IOCTL_SYNCOBJ_WAIT, &a);
	if (first) {
		*first = a.first_signaled;
	}
	return ret < 0 ? -errno : ret;
}

int
drmSyncobjTimelineWait(int fd, uint32_t *handles, uint64_t *points, unsigned n, int64_t timeout, unsigned flags, uint32_t *first)
{
	struct drm_syncobj_timeline_wait a = { .handles = (uintptr_t)handles, .points = (uintptr_t)points, .timeout_nsec = timeout,
		.count_handles = n, .flags = flags };
	int ret = drmIoctl(fd, DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT, &a);
	if (first) {
		*first = a.first_signaled;
	}
	return ret < 0 ? -errno : ret;
}

int
drmSyncobjReset(int fd, const uint32_t *handles, uint32_t n)
{
	struct drm_syncobj_array a = { .handles = (uintptr_t)handles, .count_handles = n };
	return drmIoctl(fd, DRM_IOCTL_SYNCOBJ_RESET, &a);
}

int
drmSyncobjSignal(int fd, const uint32_t *handles, uint32_t n)
{
	struct drm_syncobj_array a = { .handles = (uintptr_t)handles, .count_handles = n };
	return drmIoctl(fd, DRM_IOCTL_SYNCOBJ_SIGNAL, &a);
}

int
drmSyncobjTimelineSignal(int fd, const uint32_t *handles, uint64_t *points, uint32_t n)
{
	struct drm_syncobj_timeline_array a = { .handles = (uintptr_t)handles, .points = (uintptr_t)points, .count_handles = n };
	return drmIoctl(fd, DRM_IOCTL_SYNCOBJ_TIMELINE_SIGNAL, &a);
}

int
drmSyncobjQuery(int fd, uint32_t *handles, uint64_t *points, uint32_t n)
{
	return drmSyncobjQuery2(fd, handles, points, n, 0);
}

int
drmSyncobjQuery2(int fd, uint32_t *handles, uint64_t *points, uint32_t n, uint32_t flags)
{
	struct drm_syncobj_timeline_array a = { .handles = (uintptr_t)handles, .points = (uintptr_t)points, .count_handles = n,
		.flags = flags };
	return drmIoctl(fd, DRM_IOCTL_SYNCOBJ_QUERY, &a);
}

int
drmSyncobjTransfer(int fd, uint32_t dst, uint64_t dst_point, uint32_t src, uint64_t src_point, uint32_t flags)
{
	struct drm_syncobj_transfer a = { .src_handle = src, .dst_handle = dst, .src_point = src_point, .dst_point = dst_point, .flags = flags };
	return drmIoctl(fd, DRM_IOCTL_SYNCOBJ_TRANSFER, &a);
}

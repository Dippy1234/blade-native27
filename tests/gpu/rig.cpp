// LD_PRELOAD library: Arch's own Mesa Intel driver on rootprobe/gpu/drm_core.h instead of the Linux kernel. No graphics
// hardware is touched. The "engine" follows each command list through our page tables and fails on an address we never mapped.
#define _GNU_SOURCE 1
#pragma clang diagnostic ignored "-Wpointer-bool-conversion"
#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <map>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include "drm-uapi/drm.h"
#include "drm-uapi/xe_drm.h"

struct gpu_facts { uint64_t memory, subslices, units; uint32_t device, revision, clock, video; };
struct gpu_pages { int fd; uint8_t *at; uint64_t size, physical; bool user; };
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake;
static std::map<uint64_t, gpu_pages *> memory;          // by made-up physical address
static std::map<uint64_t, uint8_t *> tables;
static uint64_t next_physical = 0x100000000;
static int64_t allocations;
static void gpu_lock() { pthread_mutex_lock(&lock); }
static void gpu_unlock() { pthread_mutex_unlock(&lock); }
static void gpu_wake() { pthread_cond_broadcast(&wake); }
static void *gpu_alloc(size_t n) { __atomic_add_fetch(&allocations, 1, __ATOMIC_RELAXED); return calloc(1, n); }
static void gpu_free(void *p, size_t) { __atomic_sub_fetch(&allocations, 1, __ATOMIC_RELAXED); free(p); }
static int gpu_in(void *to, uint64_t from, size_t n) { if (!from) return EFAULT; memcpy(to, (void *)from, n); return 0; }
static int gpu_out(const void *from, uint64_t to, size_t n) { if (!to) return EFAULT; memcpy((void *)to, from, n); return 0; }
static void gpu_flush(void *, size_t) {}
static uint64_t gpu_now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ull + t.tv_nsec; }
static int
gpu_sleep(int64_t ns)
{
	if (ns == INT64_MAX) return pthread_cond_wait(&wake, &lock);
	uint64_t end = gpu_now() + ns;
	timespec t = {(time_t)(end / 1000000000), (long)(end % 1000000000)};
	return pthread_cond_timedwait(&wake, &lock, &t) == ETIMEDOUT ? ETIME : 0;
}
static uint64_t *
gpu_table_page(uint64_t *physical)
{
	uint8_t *p = (uint8_t *)aligned_alloc(4096, 4096);
	memset(p, 0, 4096);
	*physical = next_physical;
	next_physical += 8192;
	tables[*physical] = p;
	return (uint64_t *)p;
}
static gpu_pages *
add(gpu_pages *p)
{
	pthread_mutex_t *l = nullptr; (void)l;
	static pthread_mutex_t own = PTHREAD_MUTEX_INITIALIZER;
	pthread_mutex_lock(&own);
	p->physical = __atomic_fetch_add(&next_physical, p->size + 4096, __ATOMIC_RELAXED);
	pthread_mutex_unlock(&own);
	return p;
}
static gpu_pages *
gpu_pages_make(uint64_t size)
{
	int fd = memfd_create("gpu", MFD_CLOEXEC);
	if (fd < 0 || ftruncate(fd, size)) return nullptr;
	gpu_pages *p = add(new gpu_pages{fd, (uint8_t *)mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0), size, 0, false});
	gpu_lock(); memory[p->physical] = p; gpu_unlock();
	return p;
}
static gpu_pages *
gpu_pages_user(void *, uint64_t at, uint64_t size)
{
	gpu_pages *p = add(new gpu_pages{-1, (uint8_t *)at, size, 0, true});
	memory[p->physical] = p;
	return p;
}
static uint64_t gpu_pages_physical(gpu_pages *p, uint64_t offset) { return offset < p->size ? p->physical + offset : 0; }
static void
gpu_pages_free(gpu_pages *p)
{
	memory.erase(p->physical);
	if (!p->user) { munmap(p->at, p->size); close(p->fd); }
	delete p;
}
static void gpu_facts(gpu_facts *f) { *f = {16ull << 30, 3, 0xffff, 0x9a60, 1, 19200000, 0}; }
static void gpu_cycles(uint64_t *cycles, uint64_t *cpu, uint64_t *delta) { *cpu = gpu_now(); *cycles = *cpu * 12 / 625; *delta = 100; }
struct gpu_queue;
static int gpu_queue_make(gpu_queue *, uint64_t) { return 0; }
static void gpu_queue_free(gpu_queue *) {}
#include "../../rootprobe/gpu/drm_core.h"

static uint8_t *
real(uint64_t physical)
{
	auto t = tables.find(physical & ~4095ull);
	if (t != tables.end()) return t->second + (physical & 4095);
	auto m = memory.upper_bound(physical);
	if (m == memory.begin()) return nullptr;
	m--;
	return physical - m->first < m->second->size ? m->second->at + (physical - m->first) : nullptr;
}

static uint32_t *
walk(uint64_t top, uint64_t address)
{
	uint64_t at = top;
	for (int shift = 39; shift >= 12; shift -= 9) {
		uint64_t *table = (uint64_t *)real(at);
		uint64_t entry = table ? table[address >> shift & 511] : 0;
		if ((entry & 3) != 3 || (entry & 0x200)) return nullptr;
		at = entry & 0x7ffffff000ull;
	}
	return at == gpu_scratch[0].physical ? nullptr : (uint32_t *)real(at + (address & 4092));
}

static uint64_t lists, commands, broken;
static bool
follow(uint64_t top, uint64_t address)
{
	uint64_t back = 0;
	for (uint64_t steps = 0; steps < 10000000; steps++, commands++) {
		uint32_t *w = walk(top, address), *low, *high;
		if (!w) { fprintf(stderr, "rig: command at %#lx is not mapped\n", address); return false; }
		uint32_t type = *w >> 29, op = *w >> 23 & 63, words;
		if (type == 0 && op == 0x0a) {
			if (!back) return true;
			address = back; back = 0;
			continue;
		}
		if (type == 0 && op == 0x31) {
			low = walk(top, address + 4); high = walk(top, address + 8);
			if (!low || !high) return false;
			if (*w >> 22 & 1) back = address + 12;
			address = ((uint64_t)*high << 32 | *low) & 0xfffffffffffc;
			continue;
		}
		if (type == 0) words = op < 0x10 ? 1 : (*w & 0xff) + 2;
		else if (type == 2) words = (*w & 0xff) + 2;
		else if (type == 3) words = (*w >> 27) == 13 ? 1 : (*w & 0xff) + 2;   // the second kind of 3D command is one word
		else { fprintf(stderr, "rig: %#x at %#lx is no command\n", *w, address); return false; }
		address += words * 4;
	}
	return false;
}

static void *
engine(void *)
{
	gpu_job job;
	gpu_lock();
	for (;;) {
		if (!gpu_next(&job)) { gpu_sleep(INT64_MAX); continue; }
		lists++;
		if (!follow(job.queue->space->top->physical, job.address)) broken++;
		if (getenv("RIG_HANG")) { gpu_unlock(); usleep(20000); gpu_lock(); }
		gpu_finish(&job, getenv("RIG_HANG") != nullptr);
	}
	return nullptr;
}

static void
engine_start()
{
	static bool started;
	gpu_lock();
	if (!started) {
		started = true;
		pthread_condattr_t a; pthread_condattr_init(&a); pthread_condattr_setclock(&a, CLOCK_MONOTONIC); pthread_cond_init(&wake, &a);
		pthread_t t; pthread_create(&t, nullptr, engine, nullptr);
	}
	gpu_unlock();
}
#ifdef RIG_SHIM
// The way it goes on macOS: Mesa, then mesa/blade/bladedrm.c, then IOKit (here: the functions below), then the core.
#include "fake/IOKit/IOKitLib.h"
#define NODE "/dev/dri/renderD128"
#define REAL(name) static auto real_##name = (decltype(&name))dlsym(RTLD_NEXT, #name)
struct mapping { uint32_t c, object; uint64_t size; };
static std::map<uint32_t, gpu_client *> clients;
static std::map<uint64_t, mapping> mappings;
static bool shim_fd[1024];
static uint64_t calls, not_found, left_open;     // left_open: mappings the driver had not ended at close
extern "C" {
int bladedrm_open(const char *, int, ...);
int bladedrm_close(int);
void *bladedrm_mmap(void *, size_t, int, int, int, off_t);
int bladedrm_munmap(void *, size_t);
int bladedrm_stat(const char *, struct stat *);
int drmIoctl(int, unsigned long, void *);
const char *IOServiceMatching(const char *name) { return name; }
io_service_t IOServiceGetMatchingService(mach_port_t, const char *name) { return strcmp(name, "BladeGPU") ? 0 : 7; }
mach_port_t mach_task_self(void) { return 1; }
kern_return_t IOObjectRelease(io_object_t) { return 0; }
kern_return_t
IOServiceOpen(io_service_t s, mach_port_t, uint32_t type, io_connect_t *c)
{
	static uint32_t next = 100;
	if (s != 7 || type) return 1;
	engine_start();
	gpu_lock();
	clients[*c = next++] = new gpu_client();
	gpu_unlock();
	return 0;
}
kern_return_t
IOServiceClose(io_connect_t c)
{
	auto it = clients.find(c);
	if (it == clients.end()) return 1;
	REAL(munmap);
	for (auto m = mappings.begin(); m != mappings.end();) if (m->second.c == c) { real_munmap((void *)m->first, m->second.size); m = mappings.erase(m); left_open++; } else m++;
	gpu_client_end(it->second); delete it->second; clients.erase(it);
	return 0;
}
kern_return_t
IOConnectCallScalarMethod(io_connect_t c, uint32_t selector, const uint64_t *in, uint32_t ins, uint64_t *out, uint32_t *outs)
{
	auto it = clients.find(c);
	if (it == clients.end() || selector || ins != 2 || *outs != 1) return 1;
	__atomic_add_fetch(&calls, 1, __ATOMIC_RELAXED);
	out[0] = (uint32_t)gpu_call(it->second, (uint32_t)in[0], in[1]);
	return 0;
}
kern_return_t
IOConnectMapMemory64(io_connect_t c, uint32_t object, mach_port_t, mach_vm_address_t *at, mach_vm_size_t *size, uint32_t options)
{
	REAL(mmap);
	gpu_lock();
	gpu_object *o = clients.count(c) ? (gpu_object *)gpu_find(clients[c], object, GPU_OBJECT) : nullptr;
	// As IOMemoryDescriptor::makeMapping: the same memory again is the same mapping, at the same address.
	for (auto &m : mappings) if (o && (options & kIOMapAnywhere) && m.second.c == c && m.second.object == object) {
		*at = m.first; *size = m.second.size;
		gpu_unlock();
		return 0;
	}
	void *p = o ? real_mmap(options & kIOMapOverwrite ? (void *)*at : nullptr, o->size, PROT_READ | PROT_WRITE,
	    MAP_SHARED | (options & kIOMapOverwrite ? MAP_FIXED : 0), o->pages->fd, 0) : MAP_FAILED;
	if (p != MAP_FAILED) mappings[*at = (uint64_t)p] = {c, object, *size = o->size};
	gpu_unlock();
	return p == MAP_FAILED;
}
kern_return_t
IOConnectUnmapMemory64(io_connect_t c, uint32_t object, mach_port_t, mach_vm_address_t at)
{
	REAL(munmap);
	gpu_lock();
	auto it = mappings.find(at);            // as IOKit: the object must still be there and the address be the whole one's
	bool good = it != mappings.end() && it->second.c == c && it->second.object == object && clients.count(c) && gpu_find(clients[c], object, GPU_OBJECT);
	if (good) { real_munmap((void *)at, it->second.size); mappings.erase(it); } else not_found++;
	gpu_unlock();
	return !good;
}
int
open(const char *path, int flags, ...)
{
	va_list l; va_start(l, flags); int mode = va_arg(l, int); va_end(l);
	REAL(open);
	if (!path || strcmp(path, NODE)) return real_open(path, flags, mode);
	int fd = bladedrm_open(path, flags);
	if (fd >= 0) shim_fd[fd] = true;
	return fd;
}
int open64(const char *path, int flags, ...) { va_list l; va_start(l, flags); int mode = va_arg(l, int); va_end(l); return open(path, flags, mode); }
int
close(int fd)
{
	REAL(close);
	if (fd < 0 || fd >= 1024 || !shim_fd[fd]) return real_close(fd);
	shim_fd[fd] = false;
	return bladedrm_close(fd);
}
int
ioctl(int fd, unsigned long request, ...) noexcept
{
	va_list l; va_start(l, request); void *arg = va_arg(l, void *); va_end(l);
	REAL(ioctl);
	return fd >= 0 && fd < 1024 && shim_fd[fd] ? drmIoctl(fd, request, arg) : real_ioctl(fd, request, arg);
}
void *
mmap(void *at, size_t size, int prot, int flags, int fd, off_t offset) noexcept
{
	REAL(mmap);
	return fd >= 0 && fd < 1024 && shim_fd[fd] ? bladedrm_mmap(at, size, prot, flags, fd, offset) : real_mmap(at, size, prot, flags, fd, offset);
}
void *mmap64(void *at, size_t size, int prot, int flags, int fd, off_t offset) noexcept { return mmap(at, size, prot, flags, fd, offset); }
int
munmap(void *at, size_t size) noexcept
{
	REAL(munmap);
	static __thread bool inside;
	if (inside) return real_munmap(at, size);
	inside = true;
	int r = bladedrm_munmap(at, size);
	inside = false;
	return r;
}
int
stat(const char *path, struct stat *st) noexcept
{
	REAL(stat);
	static __thread bool inside;
	if (inside) return real_stat(path, st);
	inside = true;
	int r = bladedrm_stat(path, st);
	inside = false;
	return r;
}
}
#else
static std::map<int, gpu_client *> clients;
#define NODE "/dev/dri/renderD128"
#define REAL(name) static auto real_##name = (decltype(&name))dlsym(RTLD_NEXT, #name)
extern "C" int
open(const char *path, int flags, ...)
{
	va_list l; va_start(l, flags); int mode = va_arg(l, int); va_end(l);
	REAL(open);
	if (strcmp(path, NODE)) return real_open(path, flags, mode);
	int fd = real_open("/dev/null", O_RDWR | O_CLOEXEC);
	engine_start();
	gpu_lock();
	clients[fd] = new gpu_client();
	gpu_unlock();
	return fd;
}
extern "C" int open64(const char *path, int flags, ...) { va_list l; va_start(l, flags); int mode = va_arg(l, int); va_end(l); return open(path, flags, mode); }
extern "C" int
close(int fd)
{
	REAL(close);
	auto c = clients.find(fd);
	if (c != clients.end()) { gpu_client_end(c->second); delete c->second; clients.erase(c); }
	return real_close(fd);
}
extern "C" int
ioctl(int fd, unsigned long request, ...) noexcept
{
	va_list l; va_start(l, request); void *arg = va_arg(l, void *); va_end(l);
	REAL(ioctl);
	auto c = clients.find(fd);
	if (c == clients.end()) return real_ioctl(fd, request, arg);
	int64_t *timeout = nullptr, asked = 0;
	if (request == DRM_IOCTL_SYNCOBJ_WAIT) timeout = (int64_t *)&((drm_syncobj_wait *)arg)->timeout_nsec;
	if (request == DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT) timeout = (int64_t *)&((drm_syncobj_timeline_wait *)arg)->timeout_nsec;
	if (timeout) { asked = *timeout; if (asked != INT64_MAX) { int64_t left = asked - (int64_t)gpu_now(); *timeout = left > 0 ? left : 0; } }
	int error = gpu_call(c->second, request & 0xff, (uint64_t)arg);
	if (timeout) *timeout = asked;
	if (error && error != ETIME) fprintf(stderr, "rig: call %#lx: %s\n", request & 0xff, strerror(error));
	if (getenv("RIG_TRACE")) fprintf(stderr, "rig: call %#lx = %d\n", request & 0xff, error);
	errno = error;
	return error ? -1 : 0;
}
extern "C" void *
mmap(void *at, size_t size, int prot, int flags, int fd, off_t offset) noexcept
{
	REAL(mmap);
	auto c = fd >= 0 && clients.size() ? clients.find(fd) : clients.end();
	if (c == clients.end()) return real_mmap(at, size, prot, flags, fd, offset);
	gpu_object *o = (gpu_object *)gpu_find(c->second, offset >> 12, GPU_OBJECT);
	if (!o || size > o->size) { errno = EINVAL; return MAP_FAILED; }
	return real_mmap(at, size, prot, flags, o->pages->fd, 0);
}
extern "C" void *mmap64(void *at, size_t size, int prot, int flags, int fd, off_t offset) noexcept { return mmap(at, size, prot, flags, fd, offset); }

// libdrm's finding of devices
struct bus { uint16_t domain; uint8_t bus, dev, func; };
struct info { uint16_t vendor, device, subvendor, subdevice; uint8_t revision; };
struct drm_device { char **nodes; int available, bustype; bus *where; info *what; };
extern "C" int
drmGetDevices2(uint32_t, drm_device **devices, int most)
{
	static char node[] = NODE;
	static char *nodes[3] = {nullptr, nullptr, node};
	static bus where = {0, 0, 2, 0};
	static info what = {0x8086, 0x9a60, 0x1a58, 0, 1};
	static drm_device d = {nodes, 4, 0, &where, &what};
	if (devices && most) devices[0] = &d;
	return 1;
}
extern "C" int drmGetDevice2(int, uint32_t flags, drm_device **d) { drmGetDevices2(flags, d, 1); return 0; }
extern "C" void drmFreeDevices(drm_device **, int) {}
extern "C" void drmFreeDevice(drm_device **) {}
struct version { int major, minor, patch, name_len; char *name; int date_len; char *date; int desc_len; char *desc; };
extern "C" version *drmGetVersion(int) { static char n[] = "xe", z[] = "0"; static version v = {1, 1, 0, 2, n, 1, z, 1, z}; return &v; }
extern "C" void drmFreeVersion(version *) {}

#endif

__attribute__((destructor)) static void
report()
{
	gpu_lock();
	fprintf(stderr, "rig: %lu lists, %lu commands, %lu broken; left: %lu bytes, %zu objects, %ld allocations, %u lists unfinished\n", lists, commands,
	    broken, gpu_total, memory.size(), allocations, (unsigned)(gpu_last - gpu_done));
#ifdef RIG_SHIM
	for (auto &m : mappings) fprintf(stderr, "rig: still mapped: object %u, %lu bytes\n", m.second.object, m.second.size);
	fprintf(stderr, "rig: %lu calls through the macOS side, %zu mappings left, %lu wrong unmaps\n", calls, mappings.size() + left_open, not_found);
#endif
	gpu_unlock();
}

// mesa/blade/bladedrm.c by itself: mapping the same object twice, releasing parts, closing, numbers used again.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include "drm-uapi/xe_drm.h"
static int failed;
#define CHECK(x) do { if (!(x)) { failed++; printf("FAILED line %d %s\n", __LINE__, #x); } } while (0)
static uint32_t
make(int fd, uint64_t size)
{
	drm_xe_gem_create a = {};
	a.size = size; a.placement = 1; a.cpu_caching = DRM_XE_GEM_CPU_CACHING_WB;
	CHECK(ioctl(fd, DRM_IOCTL_XE_GEM_CREATE, &a) == 0);
	return a.handle;
}
static uint8_t *
map(int fd, uint32_t handle, size_t size, int flags = 0, void *at = nullptr)
{
	drm_xe_gem_mmap_offset a = {};
	a.handle = handle;
	CHECK(ioctl(fd, DRM_IOCTL_XE_GEM_MMAP_OFFSET, &a) == 0);
	return (uint8_t *)mmap(at, size, PROT_READ | PROT_WRITE, MAP_SHARED | flags, fd, (off_t)a.offset);
}
int
main()
{
	const size_t K = 4096;
	int fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
	CHECK(fd >= 0);
	uint32_t h = make(fd, 16 * K);
	uint8_t *a = map(fd, h, 2 * K), *b = map(fd, h, 4 * K);
	CHECK(a != MAP_FAILED && b != MAP_FAILED);
	a[0] = 11; b[2 * K] = 22;
	CHECK(munmap(b, 2 * K) == 0);               // Mesa's way to an offset: drop the front
	CHECK(a[0] == 11 && b[2 * K] == 22);
	CHECK(munmap(b + 2 * K, 2 * K) == 0);
	a[1] = 33;                                  // the first user is still there
	CHECK(a[0] == 11 && a[1] == 33);
	CHECK(munmap(a, 2 * K) == 0);
	uint8_t *again = map(fd, h, 16 * K);
	CHECK(again != MAP_FAILED && again[0] == 11 && again[2 * K] == 22);
	errno = 0;
	CHECK(map(fd, h, K, MAP_FIXED, a) == MAP_FAILED && errno == ENOTSUP && again[0] == 11);
	drm_gem_close c = {};
	c.handle = h;
	CHECK(ioctl(fd, DRM_IOCTL_GEM_CLOSE, &c) == 0);
	uint32_t next = make(fd, 16 * K);           // the same number, other memory
	CHECK(next == h);
	uint8_t *n = map(fd, next, 16 * K);
	CHECK(n != MAP_FAILED);
	n[0] = 44;
	CHECK(n[0] == 44 && n[2 * K] != 22);
	uint8_t *plain = (uint8_t *)mmap(nullptr, K, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(plain != MAP_FAILED && munmap(plain, K) == 0);
	CHECK(close(fd) == 0);
	CHECK(open("/dev/dri/card0-none", O_RDWR) == -1);
	printf("%s\n", failed ? "macOS side check FAILED" : "macOS side check passed");
	return failed != 0;
}

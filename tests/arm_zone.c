// What Chromium does: its own allocator becomes the process's default. Then Intel code asks for memory a great many times (qsort_b, strdup, CFString).
#include <CoreFoundation/CoreFoundation.h>
#include <malloc/malloc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
static malloc_zone_t z; static malloc_introspection_t zi; static malloc_zone_t *sys; static char *pool; static size_t used; static long calls[8];
enum { POOL = 64 << 20 };
static int ours(const void *p) { return (char *)p >= pool && (char *)p < pool + POOL; }
static void *take(size_t n) { size_t a = (n + 31) & ~15ul; size_t at = __atomic_fetch_add(&used, a, __ATOMIC_RELAXED); if (at + a > POOL) return 0; *(size_t *)(pool + at) = n; return pool + at + 16; }
static size_t zsize(malloc_zone_t *q, const void *p) { calls[0]++; return ours(p) ? ((size_t *)p)[-2] : 0; }
static void *zmalloc(malloc_zone_t *q, size_t n) { calls[1]++; return take(n); }
static void *zcalloc(malloc_zone_t *q, size_t a, size_t b) { calls[2]++; return take(a * b); }
static void *zvalloc(malloc_zone_t *q, size_t n) { return sys->valloc(sys, n); }
static void zfree(malloc_zone_t *q, void *p) { calls[3]++; if (!ours(p)) malloc_zone_free(sys, p); }
static void *zrealloc(malloc_zone_t *q, void *p, size_t n) { calls[4]++; void *r = take(n); if (p) { size_t o = ours(p) ? ((size_t *)p)[-2] : malloc_size(p); memcpy(r, p, o < n ? o : n); } return r; }
static void *zmemalign(malloc_zone_t *q, size_t a, size_t n) { return sys->memalign(sys, a, n); }
static void zdef(malloc_zone_t *q, void *p, size_t n) { zfree(q, p); }
static size_t good(malloc_zone_t *q, size_t n) { return (n + 15) & ~15ul; }
static void nop(malloc_zone_t *q) {}
static boolean_t yes(malloc_zone_t *q) { return 1; } static boolean_t no(malloc_zone_t *q) { return 0; }
static void stat(malloc_zone_t *q, malloc_statistics_t *s) { memset(s, 0, sizeof *s); }
static kern_return_t en(task_t t, void *c, unsigned m, vm_address_t a, memory_reader_t r, vm_range_recorder_t v) { return 0; }
static malloc_zone_t *first(void) { vm_address_t *l; unsigned n; malloc_get_all_zones(mach_task_self(), 0, &l, &n); return (malloc_zone_t *)l[0]; }
int main(int argc, char **argv) {
	pool = mmap(0, POOL, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0); malloc_default_zone(); malloc_default_purgeable_zone(); sys = first();
	void *old = malloc(100); strcpy(old, "old");
	z.size = zsize; z.malloc = zmalloc; z.calloc = zcalloc; z.valloc = zvalloc; z.free = zfree; z.realloc = zrealloc; z.memalign = zmemalign; z.free_definite_size = zdef; z.version = 9; z.zone_name = argc > 1 ? argv[1] : "PartitionAlloc";
	zi.good_size = good; zi.check = yes; zi.force_lock = nop; zi.force_unlock = nop; zi.reinit_lock = nop; zi.zone_locked = no; zi.statistics = stat; zi.enumerator = en; z.introspect = &zi;
	malloc_zone_register(&z); malloc_zone_unregister(sys); malloc_zone_register(sys);
	printf("default is ours: %d\n", first() == &z);
	void *direct = z.malloc(&z, 333); printf("the zone knows its own: %d, owner found: %d\n", z.size(&z, direct) >= 333, malloc_zone_from_ptr(direct) == &z); z.free(&z, direct);
	void *own = take(200); strcpy(own, "own"); printf("size of the app's own piece: %zu\n", malloc_size(own));
	own = realloc(own, 5000); printf("moved: %s, big enough: %d\n", (char *)own, malloc_size(own) >= 5000); free(own);
	void *own2 = take(64); free(own2); printf("freed by the app's code: %ld\n", calls[3]);
	old = realloc(old, 9000); printf("old piece: %s\n", (char *)old); free(old);
	char *c = calloc(1000, 3); int bad = 0; for (int i = 0; i < 3000; i++) bad |= c[i]; printf("calloc clean: %d\n", !bad); free(c);
	void *al = 0; int r = posix_memalign(&al, 4096, 100); printf("aligned: %d %d\n", r, (int)((uintptr_t)al & 4095)); free(al); free(NULL);
	uint64_t t0 = mach_absolute_time(); mach_timebase_info_data_t tb; mach_timebase_info(&tb); long n = 20000; size_t len = 0;
	for (long i = 0; i < n; i++) { char *s = strdup("a piece of text"); len += strlen(s); free(s); CFStringRef f = CFStringCreateWithFormat(0, 0, CFSTR("%ld and %ld"), i, len); len += CFStringGetLength(f); CFRelease(f); }
	fprintf(stderr, "%s: %.0f ns for a strdup and a CFString\n", z.zone_name, (double)(mach_absolute_time() - t0) * tb.numer / tb.denom / n);
	printf("text %zu\n", len); return 0; }

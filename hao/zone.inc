/* The allocator of a Chromium program (Electron, Chrome, CEF) and macOS's own libraries.
 *
 * Such a program makes its allocator, PartitionAlloc, the process's default malloc zone. Its functions are
 * ARM code: every malloc and free of every Intel library in the process (Apple's shader compiler, AppKit,
 * CoreFoundation, Metal, hao itself) then calls ARM code through a plain pointer, which is a processor fault
 * and a trip through the translator, millions of times. So when a zone with one of Chromium's two names is
 * registered, native functions take the places of its functions. Memory asked for through the zone comes
 * from macOS's zone, as it would without the program's zone. Whatever that zone does not own (memory the program
 * itself took from PartitionAlloc, in its operator new) still goes to the program's functions. The zone stays the first
 * one, as the program checks. PartitionAlloc hands memory it does not manage back to free(), so the program
 * may delete either kind. Other programs' zones are left as they are. */
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <malloc/malloc.h>

typedef struct { malloc_zone_t *zone; malloc_zone_t was; } zone_front;
static zone_front zone_fronts[4];
static unsigned zone_nfronts;
static malloc_zone_t *zone_sys;                 /* macOS's zone, the default before the program came */
static pthread_mutex_t zone_lock = PTHREAD_MUTEX_INITIALIZER;

static const malloc_zone_t *zone_was(const malloc_zone_t *z)
{
    for (unsigned k = 0, n = __atomic_load_n(&zone_nfronts, __ATOMIC_ACQUIRE); k < n; k++)
        if (zone_fronts[k].zone == z) return &zone_fronts[k].was;
    abort();                                    /* these functions are only ever in a zone listed there */
}
static size_t zone_owns(const void *p) { return p ? zone_sys->size(zone_sys, p) : 0; }

/* The zone answers for all it hands out: SQLite asks its size function directly (a 0 there was a crash) */
static size_t zf_size(malloc_zone_t *z, const void *p)
{
    size_t n = zone_owns(p);
    return n ? n : zone_was(z)->size(z, p);
}
static void *zf_malloc(malloc_zone_t *z, size_t n) { (void)z; return zone_sys->malloc(zone_sys, n); }
static void *zf_calloc(malloc_zone_t *z, size_t a, size_t n) { (void)z; return zone_sys->calloc(zone_sys, a, n); }
static void *zf_valloc(malloc_zone_t *z, size_t n) { (void)z; return zone_sys->valloc(zone_sys, n); }
static void *zf_memalign(malloc_zone_t *z, size_t a, size_t n) { (void)z; return zone_sys->memalign(zone_sys, a, n); }
static void zf_free(malloc_zone_t *z, void *p)
{
    if (!p) return;
    if (zone_owns(p)) zone_sys->free(zone_sys, p); else zone_was(z)->free(z, p);
}
static void zf_free_definite(malloc_zone_t *z, void *p, size_t n)
{
    if (!p) return;
    if (zone_owns(p)) zone_sys->free(zone_sys, p); else zone_was(z)->free_definite_size(z, p, n);
}
static void zf_try_free(malloc_zone_t *z, void *p)
{
    if (!p) return;
    if (zone_owns(p)) zone_sys->free(zone_sys, p); else zone_was(z)->try_free_default(z, p);
}
static void *zf_realloc(malloc_zone_t *z, void *p, size_t n)
{
    return !p || zone_owns(p) ? zone_sys->realloc(zone_sys, p, n) : zone_was(z)->realloc(z, p, n);
}
static unsigned zf_batch_malloc(malloc_zone_t *z, size_t n, void **out, unsigned count)
{
    unsigned k = 0;
    (void)z;
    while (k < count && (out[k] = zone_sys->malloc(zone_sys, n))) k++;
    return k;
}
static void zf_batch_free(malloc_zone_t *z, void **p, unsigned count)
{
    for (unsigned k = 0; k < count; k++) { zf_free(z, p[k]); p[k] = NULL; }
}
static size_t zf_good_size(malloc_zone_t *z, size_t n) { (void)z; return zone_sys->introspect->good_size(zone_sys, n); }

static bool zone_native(const void *f) { uint64_t a = (uint64_t)(uintptr_t)f; return a && !hao_image_for_code(a) && !hao_guest_gen(a) && !hao_is_trap(a); }
/* f, a function of the program's zone, for native callers */
static void *zone_thunk(const void *f) { return f ? (void *)(uintptr_t)hao_thunk_for((uint64_t)(uintptr_t)f) : NULL; }

static void zone_take(malloc_zone_t *z)
{
    if (!z || !z->zone_name || (strcmp(z->zone_name, "PartitionAlloc") && strcmp(z->zone_name, "DelegatingDefaultZoneForPartitionAlloc"))) return;
    if (z->version < 5 || !hao_image_for_code((uint64_t)(uintptr_t)z->malloc) || !z->size || !z->free || !z->realloc) return;
    hao_crit_enter();
    pthread_mutex_lock(&zone_lock);
    if (!zone_sys) {
        vm_address_t *list = NULL;
        unsigned n = 0;
        if (malloc_get_all_zones(mach_task_self(), NULL, &list, &n) == KERN_SUCCESS && n) {
            malloc_zone_t *s = (malloc_zone_t *)list[0];
            if (s && s->version >= 5 && zone_native(s->size) && zone_native(s->malloc) && zone_native(s->free) && zone_native(s->calloc) &&
                zone_native(s->realloc) && zone_native(s->valloc) && zone_native(s->memalign) && s->introspect && zone_native(s->introspect->good_size))
                zone_sys = s;
        }
    }
    malloc_zone_t *sys = zone_sys;
    pthread_mutex_unlock(&zone_lock);
    hao_crit_leave();
    if (!sys) return;
    malloc_zone_t was = {0}, now;
    const unsigned v = z->version;
    size_t len = offsetof(malloc_zone_t, memalign) + sizeof was.memalign;
    if (v >= 6) len = offsetof(malloc_zone_t, free_definite_size) + sizeof was.free_definite_size;
    if (v >= 13) len = offsetof(malloc_zone_t, try_free_default) + sizeof was.try_free_default;
    memcpy(&was, z, len);
    now = was;
    was.size = zone_thunk(was.size);
    was.free = zone_thunk(was.free);
    was.realloc = zone_thunk(was.realloc);
    was.free_definite_size = zone_thunk(was.free_definite_size);
    was.try_free_default = zone_thunk(was.try_free_default);
    now.size = zf_size;
    now.malloc = zf_malloc;
    now.calloc = zf_calloc;
    now.valloc = zf_valloc;
    now.free = zf_free;
    now.realloc = zf_realloc;
    if (now.batch_malloc) now.batch_malloc = zf_batch_malloc;
    if (now.batch_free) now.batch_free = zf_batch_free;
    if (now.memalign) now.memalign = zf_memalign;
    if (v >= 6 && now.free_definite_size) now.free_definite_size = zf_free_definite;
    if (v >= 13 && now.try_free_default) now.try_free_default = zf_try_free;
    hao_crit_enter();
    pthread_mutex_lock(&zone_lock);
    unsigned k = zone_nfronts;
    bool known = false;
    for (unsigned j = 0; j < k; j++) known |= zone_fronts[j].zone == z;
    if (!known && k < sizeof zone_fronts / sizeof *zone_fronts) {
        zone_fronts[k].zone = z;
        zone_fronts[k].was = was;
        __atomic_store_n(&zone_nfronts, k + 1, __ATOMIC_RELEASE);
        /* fails, and leaves the zone as it is, where the program keeps it in read-only memory */
        if (mach_vm_write(mach_task_self(), (mach_vm_address_t)z, (vm_offset_t)&now, (mach_msg_type_number_t)len) == KERN_SUCCESS && z->introspect) {
            size_t (*g)(malloc_zone_t *, size_t) = zf_good_size;
            (void)mach_vm_write(mach_task_self(), (mach_vm_address_t)&z->introspect->good_size, (vm_offset_t)&g, sizeof g);
        }
    }
    pthread_mutex_unlock(&zone_lock);
    hao_crit_leave();
}

static void trap_zone_register(hao_thread *t, uint64_t arg)
{
    hao_cpu *c = &t->cpu;
    (void)arg;
    malloc_zone_t *z = (malloc_zone_t *)(uintptr_t)c->x[0];
    zone_take(z);
    malloc_zone_register(z);
}
static const char *const zone_names[] = {"_malloc_zone_register"};
static hao_name_index zone_index = HAO_NAME_INDEX(zone_names, NULL);
bool hao_zone_interpose(const char *name, uint64_t *addr)
{
    long i = hao_name_find(&zone_index, name);
    if (i < 0) return false;
    *addr = hao_trap_address(name, trap_zone_register, 0);
    return true;
}
void hao_zone_interpose_names(hao_name_fn cb, void *ctx) { hao_name_each(&zone_index, cb, ctx); }

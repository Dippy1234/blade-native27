// Apple's own decision code (CoreDisplay, 26B131) on a made-up display pipe, and our bladePipeLook on the same one.
// The code is mapped with the slide the laptop had. test_pipe_state.py writes look.inc from the plugin's real source.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <vector>
#include <pthread.h>
#include <sys/mman.h>
static const uint64_t S = 0x7361000, IMAGE = 0x7ff8078a0000;
static uint64_t gTime = 5000000000ull;
static char gArgs[64], gSaid[8192];
typedef uint64_t mach_vm_size_t, mach_vm_address_t;
#define KERN_SUCCESS 0
#define CLOCK_UPTIME_RAW 8
static int mach_task_self() { return 0; }
static int mach_vm_read_overwrite(int, uint64_t from, size_t n, uint64_t to, mach_vm_size_t *got) { memcpy((void *)to, (void *)from, n); *got = n; return 0; }
static bool xcmIsWindowServer() { return true; }
static uint32_t _dyld_image_count() { return 2; }
static const char *_dyld_get_image_name(uint32_t i) { return i ? "/System/Library/Frameworks/CoreDisplay.framework/Versions/A/CoreDisplay" : "/usr/lib/dyld"; }
static const void *_dyld_get_image_header(uint32_t) { return (void *)(IMAGE + S); }
static int sysctlbyname(const char *, void *to, size_t *, void *, size_t) { strcpy((char *)to, gArgs); return 0; }
static uint64_t clock_gettime_nsec_np(int) { return gTime; }
static size_t stackSize() { pthread_attr_t a; void *at; size_t n; pthread_getattr_np(pthread_self(), &a); pthread_attr_getstack(&a, &at, &n); pthread_attr_destroy(&a); return n; }
static void *stackTop() { pthread_attr_t a; void *at; size_t n; pthread_getattr_np(pthread_self(), &a); pthread_attr_getstack(&a, &at, &n); pthread_attr_destroy(&a); return (char *)at + n; }
#define pthread_get_stackaddr_np(t) stackTop()
#define pthread_get_stacksize_np(t) stackSize()
#define say(...) (snprintf(gSaid + strlen(gSaid), sizeof(gSaid) - strlen(gSaid), __VA_ARGS__))
#define fprintf(where, ...) say(__VA_ARGS__)
#include "look.inc"
#undef fprintf

static uint8_t pipe_[0x1000] __attribute__((aligned(16))), wanted[0x100], shown[0x100], display[0x1000], device[0x1000], priv[0x1000], caps[0x200], planes[0x200], table[0x200];
static uint8_t lin[0x40], gamma_[0x40], csc[0x40], surface[0x40];
template <class T> static void put(void *at, size_t o, T v) { memcpy((uint8_t *)at + o, &v, sizeof(v)); }
template <class T> static T get(void *at, size_t o) { T v; memcpy(&v, (uint8_t *)at + o, sizeof(v)); return v; }
static const int STEPS[] = {0x28, 0x34, 0x40, 0x4c, 0x58};
static void jump(uint64_t at, const void *to) { uint8_t c[12] = {0x48, 0xb8}; put(c, 2, (uint64_t)to); c[10] = 0xff; c[11] = 0xe0; memcpy((void *)(at + S), c, 12); }
static void nothing(uint64_t at) { *(uint8_t *)(at + S) = 0xc3; }
static void bad() { puts("FAIL: Apple's code reported an error"); exit(1); }
static void planeList(uint32_t **out, void *) { uint32_t *p = (uint32_t *)calloc(1, 4); out[0] = p; out[1] = out[2] = p + 1; }
static bool yes() { return true; }
struct two { uint64_t a, b; };
static two gammaKind() { return {1024, 0x200}; }
static void (*gLook)();
static void look() { bladePipeLook(); }

static void state(uint32_t step, uint32_t linear) {
    memset(wanted, 0, sizeof wanted); memset(shown, 0, sizeof shown);
    put<uint32_t>(wanted, 4, 2); put<uint32_t>(shown, 4, 2);
    for (int o : STEPS) { put<uint32_t>(wanted, o, step); put<uint32_t>(shown, o, step); if (step == 2) wanted[o + 5] = 1; }
    put(lin, 0, linear); put<uint32_t>(gamma_, 0, 0x00080004); put<uint32_t>(csc, 0, 0x00080004);
    pipe_[0x290] = pipe_[0x291] = pipe_[0x940] = 0;
    put<uint32_t>(pipe_, 0x2b0, 2);
}
// Apple's AreOperationsSupportedInHW: may this picture go to the display without the pass?
static int supported(uint32_t *why) {
    struct { uint8_t *from, *to, *end; } r;
    ((void (*)(void *, void *, int))(0x7ff8079596e2 + S))(&r, pipe_, 1);
    if (r.to - r.from != 0x14) { puts("FAIL: no answer"); exit(1); }
    *why = get<uint32_t>(r.from, 0x10);
    return r.from[8];
}
// A pass as RunGPUDisplayPipe starts it: its own call, RunFullDisplayPipe's own first instructions, then our look.
extern "C" void runPass(void *pipe, uint64_t to);
asm(".globl runPass\nrunPass: push %rbp\n mov %rsp,%rbp\n push %r14\n push %rbx\n mov %rdi,%r14\n xor %ebx,%ebx\n jmp *%rsi\n"
    ".globl passBack\npassBack: pop %rbx\n pop %r14\n pop %rbp\n ret\n"
    ".globl inPass\ninPass: call lookFromAsm\n add $0x4d8,%rsp\n pop %rbx\n pop %r12\n pop %r13\n pop %r14\n pop %r15\n pop %rbp\n ret\n");
extern "C" void passBack(); extern "C" void inPass(); extern "C" void lookFromAsm() { look(); }
static void pass() { runPass(pipe_, 0x7ff8079637b3 + S); }
static void insideCommit() { ((void (*)())(0x7ff807963ea8 + 0x100 + S))(); }
static int failed;
static void check(bool ok, const char *what) { printf("%s: %s\n", ok ? "ok" : "FAIL", what); failed += !ok; }


// The screen's answer (the driver's real case 0x711), then IOPresentment's own code that packs and unpacks it.
static uint32_t gColour = 1;
static bool PE_parse_boot_argn(const char *name, void *to, int) { if (strcmp(name, "blade-color")) return false; memcpy(to, &gColour, 4); return true; }
static int answer(uint32_t kind, uint8_t *out, size_t outCap) {
    enum { kIOReturnSuccess, kIOReturnBadArgument, kIOReturnUnsupported };
    uint32_t in[2] = {0, kind}, capFlag = 0; size_t inSize = 6508, *outSize = &outCap; int ret = -1;
    switch (0x711) {
#include "answer.inc"
    }
    return ret;
}
struct Thing { std::vector<std::pair<const void *, const void *>> in; uint8_t number[8]; };
static void *newThing() { return new Thing(); }
static void *newNumber(void *, long kind, const void *from) { Thing *t = new Thing(); memcpy(t->number, from, kind == 12 ? 4 : 8); return t; }
static bool numberValue(Thing *t, long kind, void *to) { memcpy(to, t->number, kind == 12 ? 4 : 8); return true; }
static void append(Thing *t, const void *x) { t->in.push_back({nullptr, x}); }
static long countOf(Thing *t) { return (long)t->in.size(); }
static const void *valueAt(Thing *t, long i) { return t->in[i].second; }
static void setValue(Thing *t, const void *k, const void *x) { for (auto &e : t->in) if (e.first == k) { e.second = x; return; } t->in.push_back({k, x}); }
static bool valueIf(Thing *t, const void *k, const void **x) { for (auto &e : t->in) if (e.first == k) { *x = e.second; return true; } return false; }
static void keep(void *) {}
static void clear(void *at, size_t size) { memset(at, 0, size); }
static void *take(size_t size, uint64_t) { return calloc(1, size); }
static bool fixedMap(uint64_t at, size_t size) { return mmap((void *)at, size, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != MAP_FAILED; }
static bool presentment(const char *text, const char *keys) {
    if (!fixedMap(0x7ffd115b0000, 0x1c000) || !fixedMap(0x7ffd40007000, 0x3000) || !fixedMap(0x7ffd400cd000, 0x1000) || !fixedMap(0x7ffd41bb8000, 0x3000)) return false;
    FILE *f = fopen(text, "rb"), *g = fopen(keys, "rb");
    if (!f || !g || fread((void *)0x7ffd115b0000, 1, 0x1c000, f) != 0x1c000 || fread((void *)0x7ffd41bb8000, 1, 0x3000, g) != 0x3000) return false;
    static uint64_t zero[8];
    for (uint64_t a = 0x7ffd40009000; a < 0x7ffd4000a000; a += 8) *(uint64_t *)a = (uint64_t)zero;
    const struct { uint64_t slot; const void *to; } list[] = {{0x7ffd40007e10, (void *)append}, {0x7ffd40007e40, (void *)newThing}, {0x7ffd40007e50, (void *)countOf},
        {0x7ffd40007e70, (void *)valueAt}, {0x7ffd400081b8, (void *)newThing}, {0x7ffd40008208, (void *)valueIf}, {0x7ffd40008228, (void *)setValue}, {0x7ffd400083a0, (void *)newNumber},
        {0x7ffd40008418, (void *)numberValue}, {0x7ffd40008588, (void *)keep}, {0x7ffd400cd5e0, (void *)clear}, {0x7ffd400cd4d8, (void *)take}};
    for (auto &e : list) *(const void **)e.slot = e.to;
    return true;
}
// kind: our answer's number; at: where IOPresentment keeps it; pack, unpack: its functions; key: the list's name; plane entry: count, entries
static uint64_t convert(uint32_t kind, size_t at, uint64_t pack, uint64_t unpack, uint64_t key, size_t count, size_t entries) {
    static uint8_t self[0x1a000];
    memset(self, 0, sizeof self); put<uint32_t>(self, 0x428, 1);
    if (answer(kind, self + at, 6508) != 0) return ~0ull;
    Thing *list = new Thing(), *plane = new Thing();
    ((void *(*)(void *, uint32_t, uint32_t, void *))pack)(self, 0, 0, list);
    setValue(plane, (void *)key, list);
    uint64_t n = 0; void *made = nullptr;
    const int bad = ((int (*)(void *, void *, void **, uint64_t *))unpack)(nullptr, plane, &made, &n);
    if (bad) { printf("FAIL: IOPresentment refused answer %u: %#x\n", kind, bad); failed++; }
    put(planes, count, n); put(planes, entries, made);
    return n;
}
static void convertAll() {
    const uint64_t l = convert(4, 0x3718, 0x7ffd115c34fe, 0x7ffd115b7ac6, 0x7ffd41bba0c0, 0x78, 0x80);
    const uint64_t g = convert(2, 0x1dac, 0x7ffd115c3b0a, 0x7ffd115b7bd2, 0x7ffd41bba1a0, 0x88, 0x90);
    const uint64_t m = convert(1, 0x440, 0x7ffd115c380a, 0x7ffd115b7cde, 0x7ffd41bba1e0, 0x98, 0xa0);
    printf("   entries after IOPresentment: linearization %lu, gamma %lu, matrix %lu\n", l, g, m);
    check(g == 1 && m == 1, "IOPresentment keeps the gamma and matrix entries");
}
// the state in the laptop's log of 2026-12-20 15:21: "steps 3 3 0 3 2, shown the same, reasons 0x200"
static void laptop() {
    state(2, 0);
    const uint32_t kind[] = {3, 3, 0, 3, 2};
    for (int i = 0; i < 5; i++) { put(wanted, STEPS[i], kind[i]); put(shown, STEPS[i], kind[i]); }
    put<uint32_t>(wanted, 0x10, 3); put<uint32_t>(wanted, 0x1c, 3);
    put<uint32_t>(priv, 0x3e8, 2);
}
int main(int n, char **v) {
    FILE *f = fopen(v[1], "rb");
    const size_t size = 0x126000;
    uint8_t *code = (uint8_t *)mmap((void *)(IMAGE + S), size, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    uint64_t *guard = (uint64_t *)mmap((void *)(0x7ff840060000 + S), 0x1000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    void *globals = mmap((void *)(0x7ff8437a9000 + S), 0x2000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (code == MAP_FAILED || guard == MAP_FAILED || globals == MAP_FAILED || !f || fread(code, 1, size, f) != size) { puts("FAIL: not mapped"); return 1; }
    static uint64_t cookie = 0x1234;
    guard[0x670 / 8] = (uint64_t)&cookie;
    for (uint64_t a : {0x7ff8079c3ea0, 0x7ff8079c3ea6, 0x7ff8079c3ee8, 0x7ff8079c3eee}) nothing(a);
    // neighbouring import stubs are 6 bytes apart, a jump takes 12: the calls themselves are redirected instead
    static uint8_t *far = code + 0x125000;
    auto redirect = [&](uint64_t call, const void *to) { static int k; uint8_t *t = far + 16 * k++; uint64_t at = (uint64_t)t - S; jump(at, to); put<int32_t>((void *)(call + S), 1, (int32_t)((uint64_t)t - (call + S + 5))); };
    for (uint64_t a = 0x7ff8079596e2; a < 0x7ff807959d64; a++) if (*(uint8_t *)(a + S) == 0xe8) {
        const uint64_t to = a + 5 + get<int32_t>((void *)(a + S), 1);
        if (to == 0x7ff8079c3f90) redirect(a, (void *)free);
        if (to == 0x7ff8079c4008 || to == 0x7ff8079c3d86) redirect(a, (void *)bad);
    }
    int calls = 0;
    for (uint64_t a = 0x7ff8079699d4; a < 0x7ff807969b10; a++) if (*(uint8_t *)(a + S) == 0xe8) {
        const uint64_t to = a + 5 + get<int32_t>((void *)(a + S), 1);
        if (to < 0x7ff8079c3000 || to > 0x7ff8079c5000) continue;
        redirect(a, to == 0x7ff8079c3fa2 ? (void *)malloc : to == 0x7ff8079c3f90 ? (void *)free : (void *)memmove); calls++;
    }
    jump(0x7ff8078b257f, (void *)bad); jump(0x7ff8078b1470, (void *)planeList); jump(0x7ff8078b159e, (void *)yes); jump(0x7ff8078b1144, (void *)gammaKind);
    jump(0x7ff80795e56e, (void *)inPass); jump(0x7ff8079637be, (void *)passBack);
    uint8_t in[] = {0x55, 0x48, 0x89, 0xe5, 0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xd0, 0x5d, 0xc3};
    put(in, 6, (uint64_t)look); memcpy((void *)(0x7ff807963ea8 + 0x100 + S), in, sizeof in);

    put(pipe_, 0x68, caps); put(caps, 0xb0, table); put<uint64_t>(table, 0x88, 1); put(table, 0x90, planes);
    put<uint64_t>(planes, 0x78, 1); put(planes, 0x80, lin); put<uint64_t>(planes, 0x88, 1); put(planes, 0x90, gamma_); put<uint64_t>(planes, 0x98, 1); put(planes, 0xa0, csc);
    put(pipe_, 0x738, wanted); put(pipe_, 0x740, wanted + 0x60); put(pipe_, 0x610, shown); put(pipe_, 0x880, surface); put(pipe_, 0x898, display);
    put(display, 0x68, device); put(device, 0x160, priv);
    uint32_t why = 0;
    const uint32_t OLD = 0x00100000, NEW = 0x00100004;
    state(2, OLD); check(!supported(&why) && (why & 0x200), "Apple: an entry that cannot change between pictures needs the pass");
    state(2, NEW); check(supported(&why) && !why, "Apple: one that can needs no pass");
    uint8_t before[0x100], whole[0x1000]; memcpy(before, wanted, sizeof before); memcpy(whole, pipe_, sizeof whole);
    look(); check(!strstr(gSaid, "pass 1,"), "no pass is logged before one was seen");
    pass(); check(strstr(gSaid, "CoreDisplay known") && strstr(gSaid, "pass 1, other lists 0, mode 2") && strstr(gSaid, "entries linearization 1/100004, gamma 1/80004, matrix 1/80004"), "the right CoreDisplay, pipe and entries are found, and logged");
    insideCommit(); look();
    for (int i = 0; i < 600; i++) look();
    check(strstr(gSaid, "500 command lists, 1 passes"), "the count of passes is logged");
    check(!memcmp(before, wanted, sizeof before) && !memcmp(whole, pipe_, sizeof whole), "nothing of Apple's is changed");

    if (!presentment(v[2], v[3])) { puts("FAIL: IOPresentment not mapped"); return 1; }
    gColour = 0; convertAll(); laptop();
    check(get<uint64_t>(planes, 0x78) == 0, "IOPresentment: the old answer's linearization entry is dropped");
    check(!supported(&why) && why == 0x200, "Apple: the old answer gives exactly the laptop's reason, 0x200");
    gColour = 1; convertAll(); laptop();
    check(get<uint64_t>(planes, 0x78) == 1 && (get<uint32_t>(get<void *>(planes, 0x80), 0) & 4), "IOPresentment: the new answer's entry arrives, with its flag");
    check(supported(&why) && !why, "Apple: with the new answer the laptop's pictures need no pass");
    return failed != 0;
}

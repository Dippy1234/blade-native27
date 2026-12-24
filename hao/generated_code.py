"""Our changes to a copy of hao (MIT, github.com/lythka/hao-patcher): programs that write ARM code while they run (.NET, Chromium's V8, Electron).
generated_code.py SOURCE-RUNTIME COPY-RUNTIME: takes each file from the untouched source and writes the changed one into the copy.

What it does. Memory a program maps to run is already listed by hao (interpose.c xr). Code there is now translated like any other, but
- a block stays inside one 4 KB page and is found only through the table: its direct jumps leave as indirect ones, so nothing points into it;
- ARM programs must call sys_icache_invalidate after writing code: that takes the old translation out (the table entry, which the threads'
  jump caches point to, then leads to a stub that leaves for the dispatcher). Unmapping or mapping again does the same;
- the memory is never executable for the Intel processor: a call from Apple's Intel libraries into it faults, and hao's fault path runs it;
- images lie at 16 KB addresses, as on Apple's chips (V8 makes a part of its own data read-only by such pages)."""
import sys
from pathlib import Path
src,out=Path(sys.argv[1]),Path(sys.argv[2])
done={}
def edit(name,*pairs):                                          # a second edit of a file continues from the first
    t=done.get(name) or (src/name).read_text()
    for old,new in pairs:
        if t.count(old)!=1:raise SystemExit(f'{name}: {t.count(old)} times: {old[:70]!r}')
        t=t.replace(old,new)
    done[name]=t
    if not (out/name).exists() or (out/name).read_text()!=t:(out/name).write_text(t)

# --- names newer than this SDK (values: xnu's fcntl.h; the load command as in Apple's 27.3.1 files)
edit('include/hao/runtime.h',('bool hao_guest_exec_mapped(uint64_t a);','''bool hao_guest_exec_mapped(uint64_t a);
bool hao_guest_gen(uint64_t a);                             /* the same without a lock, for signal handlers too */
void hao_jit_invalidate(uint64_t a, uint64_t n);            /* the guest wrote code in [a, a+n) */
void *hao_jit_stale(void);
void hao_unw_trap(hao_thread *t, uint64_t what);
void hao_exit_trap(hao_thread *t, uint64_t unused);'''))
edit('src/loader/spawn_pref.c',('#define SAFE_OPEN','#ifndef O_CLOFORK\n#define O_CLOFORK 0x08000000\n#endif\n#define SAFE_OPEN'))
LAZY='#ifndef LC_LAZY_LOAD_DYLIB_INFO\n#define LC_LAZY_LOAD_DYLIB_INFO 0x3a\n#endif\n'
def after_includes(name,extra,*pairs):
    t=done.get(name) or (src/name).read_text();i=t.rindex('\n#include ');j=t.index('\n',i+1)+1
    edit(name,(t[i+1:j] if t.count(t[i+1:j])==1 else '\0',t[i+1:j]+extra),*pairs)
after_includes('src/loader/libval.c',LAZY)
ALIGNED='''    /* on a 16 KB address, as Apple's kernel places it: a program may protect parts of itself by such pages */
    uint64_t over = img->is_pie ? 0x4000 - PAGE : 0;
    void *region = img->is_pie ? mmap(NULL, img->vmsize + room + over, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0) : MAP_FAILED;
    if (region == MAP_FAILED && img->is_pie && room) {
        room = 0;
        region = mmap(NULL, img->vmsize + over, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    }
    if (region != MAP_FAILED && over) {
        uint64_t got = (uint64_t)(uintptr_t)region, at = got + ((lo - got) & 0x3fff), used = (img->vmsize + room + PAGE - 1) & ~(uint64_t)(PAGE - 1);
        if (at > got) munmap(region, at - got);
        if (got + used + over > at + used) munmap((void *)(uintptr_t)(at + used), got + over - at);
        region = (void *)(uintptr_t)at;
    }
'''
after_includes('src/loader/macho.c',LAZY,('    if (size && !done) DERR("missing DONE opcode");\n',''),
  ('                if (imm & BIND_SYMBOL_FLAGS_NON_WEAK_DEFINITION) DERR("strong-definition coalescing unsupported");\n',''),('''    void *region = img->is_pie ? mmap(NULL, img->vmsize + room, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0) : MAP_FAILED;
    if (region == MAP_FAILED && img->is_pie && room) {
        room = 0;
        region = mmap(NULL, img->vmsize, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    }
''',ALIGNED))

# --- the list of generated memory: merged, and readable without a lock
edit('src/bridge/abi/interpose.c',
('{"_vswprintf", 3},','{"_vswprintf", 3}, {"_vswprintf_l", 4},'),
('static pthread_mutex_t xr_lock = PTHREAD_MUTEX_INITIALIZER;','''static pthread_mutex_t xr_lock = PTHREAD_MUTEX_INITIALIZER;
/* xr's copy for readers without a lock (a fault handler, the dispatcher): valid while xs_seq is even and unchanged */
#define XS_MAX 2048
static xrange xs[XS_MAX];
static uint32_t xs_n, xs_seq;
static uint64_t xs_lo = ~0ull, xs_hi;                       /* everything lies in here; only grows */
static void xs_publish(void)                                /* under xr_lock */
{
    uint32_t s = xs_seq;
    __atomic_store_n(&xs_seq, s + 1, __ATOMIC_SEQ_CST);
    uint32_t n = nxr < XS_MAX ? (uint32_t)nxr : XS_MAX;
    for (uint32_t k = 0; k < n; k++) {
        __atomic_store_n(&xs[k].lo, xr[k].lo, __ATOMIC_RELAXED);
        __atomic_store_n(&xs[k].hi, xr[k].hi, __ATOMIC_RELAXED);
        if (xr[k].lo < xs_lo) __atomic_store_n(&xs_lo, xr[k].lo, __ATOMIC_RELAXED);
        if (xr[k].hi > xs_hi) __atomic_store_n(&xs_hi, xr[k].hi, __ATOMIC_RELAXED);
    }
    __atomic_store_n(&xs_n, n, __ATOMIC_RELAXED);
    __atomic_store_n(&xs_seq, s + 2, __ATOMIC_SEQ_CST);
}
bool hao_guest_gen(uint64_t a)
{
    if (a < __atomic_load_n(&xs_lo, __ATOMIC_RELAXED) || a >= __atomic_load_n(&xs_hi, __ATOMIC_RELAXED)) return false;
    for (;;) {
        uint32_t s = __atomic_load_n(&xs_seq, __ATOMIC_ACQUIRE);
        if (s & 1) { __builtin_ia32_pause(); continue; }    /* a few stores long; never a writer on this thread (hao_crit) */
        uint32_t lo = 0, hi = __atomic_load_n(&xs_n, __ATOMIC_RELAXED);
        bool r = false;
        while (lo < hi) {
            uint32_t mid = (lo + hi) / 2;
            if (__atomic_load_n(&xs[mid].hi, __ATOMIC_RELAXED) <= a) lo = mid + 1;
            else if (__atomic_load_n(&xs[mid].lo, __ATOMIC_RELAXED) > a) hi = mid;
            else { r = true; break; }
        }
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&xs_seq, __ATOMIC_RELAXED) == s) return r;
    }
}'''),
('''        xr[k] = (xrange){lo, hi};
        nxr++;
    }
''','''        xr[k] = (xrange){lo, hi};
        nxr++;
        if (k + 1 < nxr && xr[k + 1].lo == hi) { xr[k].hi = xr[k + 1].hi; memmove(&xr[k + 1], &xr[k + 2], (nxr - k - 2) * sizeof *xr); nxr--; }
        if (k && xr[k - 1].hi == lo) { xr[k - 1].hi = xr[k].hi; memmove(&xr[k], &xr[k + 1], (nxr - k - 1) * sizeof *xr); nxr--; }
    }
    xs_publish();
'''),
('''    pthread_mutex_unlock(&xr_lock);
    hao_crit_leave();
}

bool hao_guest_exec_mapped(uint64_t a)''','''    pthread_mutex_unlock(&xr_lock);
    hao_crit_leave();
    hao_jit_invalidate(lo, hi - lo);
}

/* what the guest may run the Intel processor must not: readable instead */
static inline int gen_prot(int prot) { return prot & PROT_EXEC ? (prot & ~PROT_EXEC) | PROT_READ : prot; }
static void trap_icache(hao_thread *t, uint64_t arg)
{
    (void)arg;
    hao_jit_invalidate(t->cpu.x[0], t->cpu.x[1]);
}

bool hao_guest_exec_mapped(uint64_t a)'''),
('    bool r = hao_wx_covers(a, n) || (hao_image_sealed_overlap(a, n) && (map || (prot & (PROT_WRITE | PROT_EXEC))));','''    bool r = hao_wx_covers(a, n) || (hao_image_sealed_overlap(a, n) && (map || (prot & (PROT_WRITE | PROT_EXEC))));
    if (r && !map && !(prot & PROT_EXEC) && !hao_wx_covers(a, n)) {     /* an app may write to its own constants again (.NET does), Apple's files' stay shut */
        hao_image *im = hao_image_sealed_at(a, n);
        if (im && im->path && strncmp(im->path, "/System/", 8) && strncmp(im->path, "/usr/", 5)) r = false;
    }'''),
('                if (kr == KERN_SUCCESS) exec = owned || (cp && (*cp & VM_PROT_EXECUTE));'.replace('                if','            if'),'''            /* a second view of an image's ARM code (V8 puts its ready-made functions near its own) */
            bool text = (mach_port_t)x[5] == mach_task_self() && x[2] && (hao_image_for_code(x[6]) || hao_image_for_code(x[6] + x[2] / 2));
            if (kr == KERN_SUCCESS) exec = owned || text || (cp && (*cp & VM_PROT_EXECUTE));'''),
('guest_mmap(a, n, prot, (int)c->x[3], (int)c->x[4], (off_t)c->x[5]);','guest_mmap(a, n, gen_prot(prot), (int)c->x[3] & ~MAP_JIT, (int)c->x[4], (off_t)c->x[5]);'),
('mprotect((void *)(uintptr_t)a, (size_t)n, prot)','mprotect((void *)(uintptr_t)a, (size_t)n, gen_prot(prot))'),
('mach_vm_protect(task, x[1], x[2], (boolean_t)x[3], (vm_prot_t)x[4]);','mach_vm_protect(task, x[1], x[2], (boolean_t)x[3], self && !(boolean_t)x[3] ? (vm_prot_t)gen_prot((int)x[4]) : (vm_prot_t)x[4]);'),
('            if (self) hao_guest_vm_note(addr, size, exec);\n','''            if (self) hao_guest_vm_note(addr, size, exec);
            if (self && exec) {
                int32_t now = VM_PROT_READ | VM_PROT_WRITE;
                if (which == MVM_MAP) memcpy(&now, sp, 4);
                else if (which != MVM_ALLOCATE) { uint64_t cp; memcpy(&cp, sp, 8); if (cp) now = *(vm_prot_t *)(uintptr_t)cp; }
                (void)mach_vm_protect(task, addr, size, FALSE, (vm_prot_t)gen_prot(now | VM_PROT_EXECUTE));
            }
'''),
('    {"__Unwind_Resume", hao_eh_trap_resume, 0},','''    {"__Unwind_Resume", hao_eh_trap_resume, 0},
    {"__exit", hao_exit_trap, 0}, {"__Exit", hao_exit_trap, 0},
    {"_unw_getcontext", hao_unw_trap, 0}, {"_unw_init_local", hao_unw_trap, 1}, {"_unw_step", hao_unw_trap, 2},
    {"_unw_get_reg", hao_unw_trap, 3}, {"_unw_set_reg", hao_unw_trap, 4}, {"_unw_get_fpreg", hao_unw_trap, 5},
    {"_unw_set_fpreg", hao_unw_trap, 6}, {"_unw_is_signal_frame", hao_unw_trap, 7}, {"_unw_get_proc_name", hao_unw_trap, 8},
    {"_unw_get_proc_info", hao_unw_trap, 8},'''),
('    {"_mmap", trap_vm, 0},','    {"_sys_icache_invalidate", trap_icache, 0}, {"___clear_cache", trap_icache_end, 0},\n    {"_mmap", trap_vm, 0},'),
('/* arg: 0 mmap, 1 mprotect, 2 munmap;','''static void trap_icache_end(hao_thread *t, uint64_t arg)     /* (start, end) */
{
    (void)arg;
    if (t->cpu.x[1] > t->cpu.x[0]) hao_jit_invalidate(t->cpu.x[0], t->cpu.x[1] - t->cpu.x[0]);
}

/* arg: 0 mmap, 1 mprotect, 2 munmap;'''))

# --- the translator
edit('src/translate/stubs_oracle.c',('hao_image *hao_image_for_code_peek(uint64_t a)','bool hao_guest_gen(uint64_t a) { (void)a; return false; }\nhao_image *hao_image_for_code_peek(uint64_t a)'))
edit('src/translate/jit.c',
    # a copy (fork) made while another thread writes translated code has a gap in the write window. Mapping over a gap with OVERWRITE ends a
    # hardened program (EXC_GUARD, DEALLOC_GAP): only the gaps are filled, page by page; the rest was inherited as it should be
    ('''        mach_vm_address_t w = wx_window;
        if (mach_vm_map(mach_task_self(), &w, WX_WINDOW, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE, MEMORY_OBJECT_NULL, 0, FALSE,
                        VM_PROT_NONE, VM_PROT_NONE, VM_INHERIT_COPY) != KERN_SUCCESS)
            __atomic_store_n(&wx_frozen, 1, __ATOMIC_RELAXED);
''','''        for (unsigned s = 0; s < WX_SLOTS; s++)
            for (uint64_t o = 0; (wx_busy >> s & 1) && o < WX_SLOT; o += WX_PAGE) {
                mach_vm_address_t w = wx_window + s * WX_SLOT + o;
                kern_return_t kr = mach_vm_map(mach_task_self(), &w, WX_PAGE, 0, VM_FLAGS_FIXED, MEMORY_OBJECT_NULL, 0, FALSE,
                                               VM_PROT_NONE, VM_PROT_NONE, VM_INHERIT_COPY);
                if (kr != KERN_SUCCESS && kr != KERN_NO_SPACE) __atomic_store_n(&wx_frozen, 1, __ATOMIC_RELAXED);
            }
'''),
('static tentry jc_none;','static tentry jc_none;\nstatic void *stale_stub;              /* the code of a block the guest wrote over: leaves for the dispatcher */'),
('    const tentry *e = lookup_entry(pc);\n    return e ? __atomic_load_n(&e->code, __ATOMIC_ACQUIRE) : NULL;','''    const tentry *e = lookup_entry(pc);
    void *code = e ? __atomic_load_n(&e->code, __ATOMIC_ACQUIRE) : NULL;
    return code == stale_stub ? NULL : code;'''),
('static pthread_mutex_t jit_lock = PTHREAD_MUTEX_INITIALIZER;\n','''static pthread_mutex_t jit_lock = PTHREAD_MUTEX_INITIALIZER;
/* The guest's own generated code: where its translated blocks start, a bit for each instruction of a 4 KB page. A block never
 * leaves its page (fetch_block). jit_lock owns it; pages are never given back, only emptied. */
typedef struct { uint64_t page; uint64_t start[16]; } gen_page;
static gen_page *gen_pages;
static uint32_t gen_mask, gen_used;
static uint64_t st_gen_blocks, st_gen_stale;
static gen_page *gen_find(uint64_t page, bool make)
{
    if (make && (!gen_pages || gen_used >= (gen_mask + 1) / 4 * 3)) {
        uint32_t n = gen_pages ? (gen_mask + 1) * 2 : 1024;
        gen_page *g = mmap(NULL, n * sizeof *g, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (g == MAP_FAILED) return NULL;
        for (uint32_t k = 0; gen_pages && k <= gen_mask; k++) if (gen_pages[k].page) {
            uint32_t h = thash(gen_pages[k].page >> 10, n - 1);
            while (g[h].page) h = (h + 1) & (n - 1);
            g[h] = gen_pages[k];
        }
        if (gen_pages) munmap(gen_pages, (gen_mask + 1) * sizeof *g);
        gen_pages = g;
        gen_mask = n - 1;
    }
    if (!gen_pages) return NULL;
    for (uint32_t h = thash(page >> 10, gen_mask);; h = (h + 1) & gen_mask) {
        if (gen_pages[h].page == page) return &gen_pages[h];
        if (gen_pages[h].page) continue;
        if (!make) return NULL;
        gen_pages[h].page = page;
        gen_used++;
        return &gen_pages[h];
    }
}
static bool gen_note(uint64_t pc)
{
    gen_page *g = gen_find(pc & ~4095ull, true);
    if (!g) return false;
    g->start[(pc & 4095) >> 8] |= 1ull << ((pc >> 2) & 63);
    st_gen_blocks++;
    return true;
}
/* jit_lock held: every table, old ones too: the threads' jump caches point into them */
static void gen_drop(uint64_t pc)
{
    for (jtab *t = table; t; t = t->prev) {
        tentry *e = jtab_find(t, pc);
        if (e->pc == pc) __atomic_store_n(&e->code, stale_stub, __ATOMIC_RELEASE);
    }
    st_gen_stale++;
}
void hao_jit_invalidate(uint64_t a, uint64_t n)
{
    if (!n || a + n < a || !__atomic_load_n(&gen_used, __ATOMIC_ACQUIRE)) return;
    hao_crit_enter();
    pthread_mutex_lock(&jit_lock);
    uint64_t end = a + n, first = a & ~4095ull;
    uint64_t pages = ((end + 4095) & ~4095ull) - first >> 12;
    bool all = pages > gen_mask;                            /* a large range: go through the pages that have code instead */
    for (uint64_t k = 0; all ? k <= gen_mask : k < pages; k++) {
        gen_page *g = all ? &gen_pages[k] : gen_find(first + (k << 12), false);
        if (!g || !g->page || g->page + 4096 <= a || g->page >= end) continue;
        /* a block that starts before a may reach into it */
        uint64_t lo = a > g->page + 4 * MAX_BLOCK_INSNS ? a - 4 * MAX_BLOCK_INSNS : g->page;
        for (int w = 0; w < 16; w++)
            for (uint64_t m = g->start[w]; m; m &= m - 1) {
                unsigned bit = (unsigned)__builtin_ctzll(m);
                uint64_t pc = g->page + 256u * (unsigned)w + 4u * bit;
                if (pc < lo || pc >= end) continue;
                g->start[w] &= ~(1ull << bit);
                gen_drop(pc);
            }
    }
    pthread_mutex_unlock(&jit_lock);
    hao_crit_leave();
}
'''),
('    bool dry;','    bool gen;           /* the guest\'s own generated code */\n    bool dry;'),
('static void exit_direct(tctx *t, uint64_t target)\n{\n','''static void exit_indirect(tctx *t, int kind);
static void exit_direct(tctx *t, uint64_t target)
{
    if (t->gen) {           /* nothing may be chained to code that can be written over */
        fl_materialize(t);
        gaddr(t, RAX, target);
        exit_indirect(t, 3 /* DX_OTHER */);
        return;
    }
'''),
('    int n = 0;\n    while (n < MAX_BLOCK_INSNS) {\n        uint64_t a = pc + 4u * (unsigned)n;\n','''    int n = 0;
    bool gen = !im && hao_guest_gen(pc);
    while (n < MAX_BLOCK_INSNS) {
        uint64_t a = pc + 4u * (unsigned)n;
        if (gen && n && !(a & 4095)) break;
'''),
('    bool live = n > 0 ? block_end_live(t, pc, insns, n) : true;','    t->gen = !t->im && !t->win && hao_guest_gen(pc);\n    bool live = n > 0 && !t->gen ? block_end_live(t, pc, insns, n) : true;'),
('        if (!insert(b[j].pc, b[j].code)) { cache_exhausted(); break; }','''        bool gen = !hao_image_for_code(b[j].pc) && hao_guest_gen(b[j].pc);
        if (gen && !gen_note(b[j].pc)) break;               /* no room to remember it: interpreted */
        if (!insert(b[j].pc, b[j].code)) { cache_exhausted(); break; }'''),
('            code = __atomic_load_n(&e->code, __ATOMIC_ACQUIRE);\n            if (__atomic_load_n(&th->jit_jc[0]','            code = __atomic_load_n(&e->code, __ATOMIC_ACQUIRE);\n            if (code == stale_stub) code = NULL;\n            else if (__atomic_load_n(&th->jit_jc[0]'),
('== c->pc) code = __atomic_load_n(&e->code, __ATOMIC_ACQUIRE);\n        else if ((how','== c->pc && __atomic_load_n(&e->code, __ATOMIC_ACQUIRE) != stale_stub) code = __atomic_load_n(&e->code, __ATOMIC_ACQUIRE);\n        else if ((how'),
('''    size_t probe_end = xb_len(&b);
''','''    size_t probe_end = xb_len(&b);
    stale_stub = b.p;       /* as the end of the probe stub: the target is in cpu.pc, NZCV in memory */
    x_mov_mi(&b, 8, xm(RBX, CPU_OFF_SCRATCH0), 0);
    x_mov_ri(&b, RAX, HAO_EXIT_BRANCH);
    x_jmp_m(&b, xm(RBX, CPU_OFF_RT_EXIT));
    while (xb_len(&b) & 15) x_int3(&b);
'''),
('void *hao_jit_translate(uint64_t pc)\n{','void *hao_jit_stale(void) { return stale_stub; }\nvoid *hao_jit_translate(uint64_t pc)\n{'))

# --- the dispatcher and the fault path
edit('src/loader/runtime.c',
('            else found = guest_lookup(h->image, symbol, &address, 0);\n','''            else found = guest_lookup(h->image, symbol, &address, 0);
            if (!found && !h->first && guest_caller) {      /* then what it links, in breadth, as dyld does for a handle */
                hao_image *q[256] = {h->image};
                for (int i = 0, n = 1; i < n && !found; i++)
                    for (int k = 0; k < q[i]->ndeps && !found; k++) {
                        if (!q[i]->dep_handle[k]) continue;     /* never opened */
                        found = dep_lookup(q[i], k + 1, symbol, &address, 1);
                        hao_image *d = q[i]->dep_image[k];
                        for (int j = 0; d && j < n; j++) if (q[j] == d) d = NULL;
                        if (d && n < 256) q[n++] = d;
                    }
            }
'''),
('    void *target = HAO_DLSYM("dlsym");\n','''    /* Intel's variants for struct and x87 results: the ARM caller calls any of them as ARM's only one */
    static const char *const intel[][2] = {{"objc_msgSend_stret", "objc_msgSend"}, {"objc_msgSend_fpret", "objc_msgSend"},
        {"objc_msgSend_fp2ret", "objc_msgSend"}, {"objc_msgSendSuper_stret", "objc_msgSendSuper"}, {"objc_msgSendSuper2_stret", "objc_msgSendSuper2"}};
    for (size_t i = 0; name && i < sizeof intel / sizeof *intel; i++)
        if (!strcmp(name, intel[i][0])) t->cpu.x[1] = (uint64_t)(uintptr_t)intel[i][1];
    void *target = HAO_DLSYM("dlsym");
'''),
('    unsigned mask = p && (p->flags & HAO_PLAN_MASKED) ? p->argmask : HAO_BR_SCAN_ALL;','''    if (hao_verbose && (pc == (uint64_t)(uintptr_t)abort || pc == (uint64_t)(uintptr_t)exit || pc == (uint64_t)(uintptr_t)_exit)) {
        fprintf(stderr, "hao: the program ends itself (%s, x0 %#llx)\\n   from %#llx", pc == (uint64_t)(uintptr_t)abort ? "abort" : "exit", (unsigned long long)c->x[0], (unsigned long long)c->x[30]);
        hao_diag_guest_addr(stderr, c->x[30]);
        for (uint64_t f = c->x[29], k = 0; f && !(f & 7) && k < 40 && f >= c->x[31] && f < c->x[31] + (1u << 20); k++, f = *(uint64_t *)f) {
            fprintf(stderr, "\\n   from %#llx", (unsigned long long)((uint64_t *)f)[1]);
            hao_diag_guest_addr(stderr, ((uint64_t *)f)[1]);
        }
        fputc('\\n', stderr);
    }
    unsigned mask = p && (p->flags & HAO_PLAN_MASKED) ? p->argmask : HAO_BR_SCAN_ALL;'''),
('    *found = true;\n    lock_loads();\n    /* Load the library','    *found = true;\n    if (!strcmp(name, "_pthread_jit_write_protect_np")) img->makes_code = true;\n    lock_loads();\n    /* Load the library'),
('static void guest_fault(hao_thread *t, int st)\n{\n    hao_cpu *c = &t->cpu;\n','''static void guest_fault(hao_thread *t, int st)
{
    hao_cpu *c = &t->cpu;
    extern bool hao_machexc_undef(hao_thread *t, uint32_t insn);
    if (st == HAO_EXIT_UDF && hao_machexc_undef(t, hao_code_read32(c->pc))) return;
'''),
('static void trap_unresolved(hao_thread *t, uint64_t name)\n{\n','''static void trap_unresolved(hao_thread *t, uint64_t name)
{
    bool found = false;     /* a library opened since may have it */
    uint64_t now = hao_resolve_import(hao_main_image, -2, (const char *)(uintptr_t)name, true, &found);
    if (now) { t->cpu.pc = now; return; }
'''),
('} else if (hao_is_trap(pc) || !hao_image_for_code(pc)) {','} else if (hao_is_trap(pc) || (!hao_image_for_code(pc) && !hao_guest_gen(pc))) {'),
('    if (rip == addr && hao_image_for_code(rip)) {','    if (rip == addr && (hao_image_for_code(rip) || hao_guest_gen(rip))) {'),
('hao_sig_stale(uc, addr) && (hao_image_for_code(addr) || hao_is_trap(addr))','hao_sig_stale(uc, addr) && (hao_image_for_code(addr) || hao_guest_gen(addr) || hao_is_trap(addr))'),
('!hao_swiftmeta_is_island(r) && !hao_image_for_code(r) && !hao_is_trap(r);','!hao_swiftmeta_is_island(r) && !hao_image_for_code(r) && !hao_guest_gen(r) && !hao_is_trap(r);'),
('    if (handle && _dyld_get_dlopen_image_header(handle) == header) {','    extern const struct mach_header *_dyld_get_dlopen_image_header(void *);\n    if (handle && _dyld_get_dlopen_image_header(handle) == header) {'))
edit('src/loader/signals.c',('    /* write back what the handler changed */\n','''    if (m->ss.pc != orig.ss.pc && !guest_brk && !synchronous(sig, si) && !(in_guest && located && at_start && t->seg)) *m = orig;
    /* write back what the handler changed */
'''),('    return h > 1 && hao_image_for_code(h) != NULL;','    return h > 1 && (hao_image_for_code(h) != NULL || hao_guest_gen(h));'))

# --- the corrections of tools/translator_fix.py (what each is for stands there), as source
import re
t=(src/'src/bridge/swift/swiftcc.c').read_text()
found=re.findall(r'#undef REFUSE\n[^\n]*\n',t)
edit('src/bridge/swift/swiftcc.c',(found[0],found[0].replace('packed','(packed || n > 16)')))
if 'packed' not in found[0]:raise SystemExit('sitepack_scan ends otherwise')

# --- Go: its tables hold the ends of its own code and compare them; a call stub there is a wrong end
edit('src/bridge/abi/fnslots.c',('    if (!n || !enabled()) { free(slots); return; }','''    for (int s = 0; s < img->nsects; s++)
        if (!strncmp(img->sects[s].sect, "__go_", 5) || strstr(img->sects[s].sect, "gopcln")) n = 0;  /* a native caller of its functions takes the fault path */
    if (img->makes_code) n = 0;                             /* .NET copies its code patterns from where such pointers point */
    if (!n || !enabled()) { free(slots); return; }'''))
edit('include/hao/macho.h',('    size_t nfnslots, capfnslots;','    size_t nfnslots, capfnslots;\n    bool makes_code;            /* it imports pthread_jit_write_protect_np: writes ARM code while it runs */'))

# --- .NET: a thread stopped by another gets new registers; an undefined instruction goes to the guest's exception port
edit('src/loader/machthread.c',
('    if (!c->host_scratch[HAO_SCRATCH_IN_GUEST] || !t->seg) {','    if (!t->seg) {      /* in a native call too: it is abandoned, as the handler asks */'),
('#include <mach/mach.h>','#include <mach/mach.h>\n#include <mach/mach_vm.h>'),
('typedef struct exc_rec { a64_ss ss; a64_ns ns; a64_es es; bool changed; } exc_rec;','''typedef struct exc_rec { a64_ss ss; a64_ns ns; a64_es es; bool changed; int type; } exc_rec;
#define ARM_DEBUG_WORDS 130'''),
('''    default:
        return KERN_INVALID_ARGUMENT;
    }
}

static kern_return_t get_state(''','''    case ARM_DEBUG_STATE64_:    /* no hardware breakpoints here: none is what a program gives back */
        return cnt < ARM_DEBUG_WORDS ? KERN_INVALID_ARGUMENT : KERN_SUCCESS;
    default:
        return KERN_INVALID_ARGUMENT;
    }
}

/* New registers for a thread that another thread stopped: they wait here until it runs again (adopt). */
#define PEND_SLOTS 32
static struct { uint32_t port; hao_thread *t; exc_rec r; } pend[PEND_SLOTS];
static long pend_slot(uint32_t port)
{
    for (long i = 0; i < PEND_SLOTS; i++) if (__atomic_load_n(&pend[i].port, __ATOMIC_ACQUIRE) == port) return i;
    return -1;
}
/* on the changed thread, in place of the translated code it stood in */
__attribute__((noreturn, force_align_arg_pointer)) static void adopt(long i)
{
    hao_thread *t = pend[i].t;
    hao_cpu *c = &t->cpu;
    exc_rec *r = &pend[i].r;
    memcpy(c->x, r->ss.x, sizeof r->ss.x);
    c->x[29] = r->ss.fp;
    c->x[30] = r->ss.lr;
    c->x[31] = r->ss.sp;
    memcpy(c->v, r->ns.v, sizeof c->v);
    a64_fpsr_write(c, r->ns.fpsr);
    a64_fpcr_write(c, r->ns.fpcr);
    hao_set_nzcv(c, r->ss.cpsr >> 28);
    c->pc = r->ss.pc;
    c->host_scratch[0] = 0;
    c->host_scratch[HAO_SCRATCH_IN_GUEST] = c->host_scratch[HAO_SCRATCH_HELPER] = 0;
    __atomic_store_n(&pend[i].port, 0, __ATOMIC_RELEASE);
    _longjmp(t->seg->jb, 1);
}
/* The caller has stopped the thread. It can take new registers only where it stands in guest code: elsewhere (a native call:
 * .NET's waiting thread turns around sched_yield) it runs on for a moment first. */
static kern_return_t set_stopped(mach_port_t port, int flavor, const uint32_t *in, mach_msg_type_number_t cnt)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    hao_thread *g = reg_find(port);
    if (!g) return KERN_INVALID_ARGUMENT;
    kern_return_t kr = KERN_INVALID_ARGUMENT;
    hao_crit_enter();
    pthread_mutex_lock(&lock);
    long i = pend_slot(port);
    if (i >= 0) kr = take_words(flavor, in, cnt, &pend[i].r.ss, &pend[i].r.ns);
    else if ((i = pend_slot(0)) >= 0)
        for (int k = 0; k < 4000; k++) {
            x86_thread_state64_t xs;
            mach_msg_type_number_t n = x86_THREAD_STATE64_COUNT;
            if ((kr = thread_get_state(port, x86_THREAD_STATE64, (thread_state_t)&xs, &n)) != KERN_SUCCESS) break;
            uint64_t pc;
            bool fh;
            if (g->cpu.host_scratch[HAO_SCRATCH_IN_GUEST] && g->seg && !__atomic_load_n(&g->crit, __ATOMIC_ACQUIRE) &&
                hao_jit_locate(xs.__rip, &pc, &fh)) {
                exc_rec *r = &pend[i].r;
                snapshot(g, false, &xs, &r->ss, &r->ns);
                if ((kr = take_words(flavor, in, cnt, &r->ss, &r->ns)) != KERN_SUCCESS) break;
                pend[i].t = g;
                xs.__rip = (uint64_t)(uintptr_t)adopt;
                xs.__rdi = (uint64_t)i;
                xs.__rsp = ((xs.__rsp - 1024) & ~15ull) - 8;
                xs.__rflags &= ~0x400ull;
                __atomic_store_n(&pend[i].port, port, __ATOMIC_RELEASE);
                kr = thread_set_state(port, x86_THREAD_STATE64, (thread_state_t)&xs, x86_THREAD_STATE64_COUNT);
                if (kr != KERN_SUCCESS) __atomic_store_n(&pend[i].port, 0, __ATOMIC_RELEASE);
                break;
            }
            kr = KERN_INVALID_ARGUMENT;
            if (thread_resume(port) != KERN_SUCCESS) break;
            if (k < 64) sched_yield(); else usleep(25);
            if (thread_suspend(port) != KERN_SUCCESS) break;
        }
    pthread_mutex_unlock(&lock);
    hao_crit_leave();
    if (hao_verbose) fprintf(stderr, "hao: registers of thread %#x set from outside (flavor %d): %d\\n", port, flavor, kr);
    return kr;
}

static kern_return_t get_state('''),
('    if (r) return put_words(flavor, &r->ss, &r->ns, &r->es, out, cnt);   /* blocked in its exception */','''    if (r) return put_words(flavor, &r->ss, &r->ns, &r->es, out, cnt);   /* blocked in its exception */
    long pi = self ? -1 : pend_slot(port);
    if (pi >= 0) return put_words(flavor, &pend[pi].r.ss, &pend[pi].r.ns, &pend[pi].r.es, out, cnt);'''),
('    exc_rec *r = port == self_port() ? NULL : live_find(port);\n    if (!r) return KERN_INVALID_ARGUMENT;','    if (port == self_port()) return KERN_INVALID_ARGUMENT;\n    exc_rec *r = live_find(port);\n    if (!r) return set_stopped(port, flavor, in, cnt);'),
('    *w++ = EXC_BAD_ACCESS;\n','    *w++ = (uint32_t)r->type;\n'),
('    r.changed = false;\n    orig = r;','    r.changed = false;\n    r.type = EXC_BAD_ACCESS;\n    orig = r;'),
('    bool listed = live_add(me, &r);','''    if (hao_verbose)
        fprintf(stderr, "hao: fault at %#llx from guest %#llx (rip %#llx, sp %#llx, lr %#llx, in guest %d) to the program's exception port\\n",
                (unsigned long long)addr, (unsigned long long)r.ss.pc, (unsigned long long)uc->uc_mcontext->__ss.__rip,
                (unsigned long long)r.ss.sp, (unsigned long long)r.ss.lr, g ? (int)g->cpu.host_scratch[HAO_SCRATCH_IN_GUEST] : -1);
    static int told;
    if (hao_verbose && told++ < 3) {
        for (int k = 0; k < 4; k++) {       /* what the first arguments point to, as text */
            char b[49] = {0};
            mach_vm_size_t got;
            if (mach_vm_read_overwrite(mach_task_self(), r.ss.x[k], 48, (mach_vm_address_t)b, &got)) continue;
            for (int i = 0; i < 48; i++) if (b[i] < 32 || b[i] > 126) b[i] = b[i] ? '.' : '_';
            fprintf(stderr, " x%d=%#llx '%s'", k, (unsigned long long)r.ss.x[k], b);
        }
        hao_diag_prefix(stderr);
        hao_diag_guest_addr(stderr, r.ss.pc);
        if (hao_image_for_code(r.ss.pc) || hao_guest_gen(r.ss.pc)) for (int k = -12; k < 4; k++) fprintf(stderr, " %08x", hao_code_read32(r.ss.pc + 4 * (int64_t)k));
        for (int k = 0; k < 29; k++) fprintf(stderr, " x%d=%llx", k, (unsigned long long)r.ss.x[k]);
        for (uint64_t f = r.ss.fp, k = 0; f && k < 12 && f > r.ss.sp && f < r.ss.sp + (1u << 20); k++, f = *(uint64_t *)f) {
            fprintf(stderr, "\\n   called from %#llx", (unsigned long long)((uint64_t *)f)[1]);
            hao_diag_guest_addr(stderr, ((uint64_t *)f)[1]);
        }
        fputc('\\n', stderr);
    }
    bool listed = live_add(me, &r);'''),
('enum { MT_GET_STATE, MT_SET_STATE,','''/* The guest's undefined instruction at t's pc, from the dispatcher: .NET restores a whole register state by one. */
bool hao_machexc_undef(hao_thread *t, uint32_t insn)
{
    exc_rec r;
    memset(&r, 0, sizeof r);
    snapshot(t, true, NULL, &r.ss, &r.ns);
    r.type = EXC_BAD_INSTRUCTION;
    uint32_t me = self_port();
    kern_return_t kr = KERN_FAILURE;
    bool listed = live_add(me, &r);
    for (int i = 0; i < 2 && kr != KERN_SUCCESS; i++) {
        exc_list k;
        if (k_get(i == 0, i == 0 ? me : mach_task_self(), EXC_MASK_BAD_INSTRUCTION, &k) != KERN_SUCCESS || !k.n || !MACH_PORT_VALID(k.p[0])) continue;
        kr = raise_one(h_pack(k.p[0], k.b[0], k.f[0]), 1 /* EXC_ARM_UNDEFINED */, insn, &r);
        mach_port_deallocate(mach_task_self(), k.p[0]);
    }
    if (listed) live_del(&r);
    if (kr != KERN_SUCCESS || !r.changed) return false;
    hao_cpu *c = &t->cpu;
    memcpy(c->x, r.ss.x, sizeof r.ss.x);
    c->x[29] = r.ss.fp;
    c->x[30] = r.ss.lr;
    c->x[31] = r.ss.sp;
    memcpy(c->v, r.ns.v, sizeof c->v);
    a64_fpsr_write(c, r.ns.fpsr);
    a64_fpcr_write(c, r.ns.fpcr);
    hao_set_nzcv(c, r.ss.cpsr >> 28);
    c->pc = r.ss.pc;
    return true;
}

enum { MT_GET_STATE, MT_SET_STATE,'''))

# --- a copy or comparison of code is about its bytes: never a call stub in place of the address (.NET's code patterns)
edit('src/bridge/abi/bridge.c',('static void make_plan(hao_plan *p,','''static bool bytes_only(const char *gname)
{
    static const char *const names[] = {"_memcpy", "_memmove", "_memcmp", "_bcopy", "_bcmp", "_memchr", "_memmem", "___memcpy_chk", "___memmove_chk"};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) if (!strcmp(gname, names[i])) return true;
    /* the same functions by the name of the processor's variant: _platform_memmove$VARIANT$Haswell */
    while (*gname == '_') gname++;
    return !strncmp(gname, "platform_mem", 12) || !strncmp(gname, "platform_bc", 11);
}

static void make_plan(hao_plan *p,'''),
('    if (!tsrc && hao_swift_fixed_abi(gname)) {','    if (!tsrc && (hao_swift_fixed_abi(gname) || bytes_only(gname))) {'))

# --- Go interrupts itself by a signal whose handler moves pc, sp and lr together. Inside an instruction (part of it done, and it would
# run again) or outside translated code the move cannot be made: then none of it is, and Go asks again a little later.
# (in the edit of signals.c above)

# --- libunwind's own interface for the guest's frames (.NET walks its stack with it; the native one knows Intel frames only)
t=(src/'src/loader/unwind.c').read_text()
end=t[t.rindex('\n}\n')-200:]
edit('src/loader/unwind.c',(end,end+r'''
/* -v: who ends the program by exit() */
static void told_exit(void)
{
    hao_thread *t = hao_current_peek();
    if (!hao_verbose || !t) return;
    uint64_t pc[48];
    int n = hao_guest_backtrace(t, pc, 48, t->cpu.x[29]);
    fprintf(stderr, "hao: exit() called\n   from %#llx", (unsigned long long)t->cpu.x[30]);
    hao_diag_guest_addr(stderr, t->cpu.x[30]);
    for (int k = 0; k < n; k++) { fprintf(stderr, "\n   from %#llx", (unsigned long long)pc[k]); hao_diag_guest_addr(stderr, pc[k]); }
    fputc('\\n', stderr);
}
void hao_exit_trap(hao_thread *t, uint64_t unused)
{
    (void)unused;
    told_exit();
    _exit((int)t->cpu.x[0]);
}
__attribute__((constructor)) static void told_exit_init(void) { atexit(told_exit); }

/* The cursor (arm64: 78 words) is ours: a state of the guest. The context (66 words) is libunwind's: x0-x28 fp lr sp pc, sign state, d0-d31. */
typedef struct { uint64_t x[32], pc, exact; double d[32]; } ucursor;
_Static_assert(sizeof(ucursor) <= 78 * 8, "libunwind's cursor on arm64");
enum { UW_CONTEXT, UW_INIT, UW_STEP, UW_GET, UW_SET, UW_GETFP, UW_SETFP, UW_SIGNAL, UW_NONE };
static uint64_t *ucursor_reg(ucursor *u, int r)
{
    if (r == UNW_REG_IP || r == 32) return &u->pc;
    if (r == UNW_REG_SP) return &u->x[31];
    return r >= 0 && r < 32 ? &u->x[r] : NULL;
}
void hao_unw_trap(hao_thread *t, uint64_t what)
{
    hao_cpu *c = &t->cpu;
    ucursor *u = (ucursor *)(uintptr_t)c->x[0];
    int r = (int)c->x[1], out = 0;
    switch (what) {
    case UW_CONTEXT: {
        uint64_t *w = (uint64_t *)(uintptr_t)c->x[0];
        for (int k = 0; k < 32; k++) w[k] = c->x[k];
        w[32] = c->x[30] & RA_MASK, w[33] = 0;
        for (int k = 0; k < 32; k++) memcpy(&w[34 + k], &c->v[k], 8);
        break;
    }
    case UW_INIT: {
        const uint64_t *w = (const uint64_t *)(uintptr_t)c->x[1];
        memcpy(u->x, w, sizeof u->x);
        u->pc = w[32], u->exact = 1;
        memcpy(u->d, w + 34, sizeof u->d);
        break;
    }
    case UW_STEP: {
        ginfo gi;
        gframe f;
        if (!glookup(u->exact ? u->pc : u->pc - 1, &gi)) break;     /* 0: the end */
        memcpy(f.x, u->x, sizeof f.x);
        memcpy(f.d, u->d, sizeof f.d);
        f.pc = u->exact ? u->pc + 1 : u->pc, f.cfa = 0;             /* the row is taken before pc */
        if (!gstep(&gi, &f)) break;
        memcpy(u->x, f.x, sizeof f.x);
        memcpy(u->d + 8, f.d + 8, 8 * sizeof(double));
        u->pc = f.pc, u->exact = 0;
        out = u->pc && glookup(u->pc - 1, &gi);
        break;
    }
    case UW_GET: case UW_SET: {
        uint64_t *p = ucursor_reg(u, r);
        if (!p) { out = UNW_EBADREG; break; }
        if (what == UW_GET) *(uint64_t *)(uintptr_t)c->x[2] = *p;
        else { *p = c->x[2]; if (p == &u->pc) u->exact = 1; }
        break;
    }
    case UW_GETFP: case UW_SETFP:
        if (r < 64 || r > 95) out = UNW_EBADREG;
        else if (what == UW_GETFP) memcpy((void *)(uintptr_t)c->x[2], &u->d[r - 64], 8);
        else memcpy(&u->d[r - 64], &c->v[0], 8);
        break;
    case UW_SIGNAL: break;
    default: out = UNW_EUNSPEC; break;
    }
    c->x[0] = (uint64_t)(uint32_t)out;
}
'''),('#include <unwind.h>','#include <libunwind.h>\n#include <unwind.h>'))

# --- a name that ends in an empty branch of a library's list of names (OpenSSL, SQLite and zlib as GOG Galaxy ships them: _BIO_new beside
# _BIO_new_file). Apple's loader takes the first branch that fits, an empty one too. At most 64 empty ones in a row: the walk always ends.
edit('src/loader/macho.c',
('/* Export-trie lookup. Every step consumes at least one byte of `name` (an\n * empty edge is malformed), so','/* Export-trie lookup. Every step consumes at least one byte of `name` (or is\n * one of at most 64 empty edges in a row), so'),
('''    const char *s = name;
    bool bad = false;
    for (;;) {
        const uint8_t *q = p;
        uint64_t term''','''    const char *s = name;
    bool bad = false;
    int empty = 0;
    for (;;) {
        const uint8_t *q = p;
        uint64_t term'''),
('''        if (*s == 0) {
            if (!term) return HAO_EXPORT_NONE;
            uint64_t flags''','''        if (*s == 0 && term) {
            uint64_t flags'''),
('if (len == 0 || len == (size_t)(end - q)) return HAO_EXPORT_NONE;   /* empty or unterminated edge */','if (len == (size_t)(end - q)) return HAO_EXPORT_NONE;   /* unterminated edge */'),
('if (!strncmp(s, edge, len)) { s += len; next','if (!strncmp(s, edge, len)) { empty = len ? 0 : empty + 1; s += len; next'),
('        if (!next) return HAO_EXPORT_NONE;\n        p = next;','        if (!next || empty > 64) return HAO_EXPORT_NONE;\n        p = next;'))

# --- features of an ARM processor that the translator really has: every ARM program may know them (Qt ends without them). They do not name
# an architecture, so macOS's own helpers still see the real machine in hw.machine, hw.cputype and hw.optional.arm64.
edit('src/translate/hostcpu.c',
('    {"hw.optional.floatingpoint", 1, NULL, true},\n    {"hw.optional.neon", 1, NULL, true},\n','''    {"hw.optional.floatingpoint", 1, NULL, false},
    {"hw.optional.neon", 1, NULL, false},
    {"hw.optional.AdvSIMD", 1, NULL, false},
    {"hw.optional.armv8_crc32", 1, NULL, false},
    {"hw.optional.arm.FEAT_CRC32", 1, NULL, false},
'''))

# --- room for very large programs (GOG Galaxy: a web engine of 400 MB whose saved translation alone is larger than the 256 MB there were).
# When the room or the table is full, every new instruction costs a search through the table and runs by itself: the program crawls.
# 1 GB of addresses is reserved, code memory is made of it in pieces of 64 MB as a program needs them, or fork would copy 1 GB each time.
# The table keeps a quarter free at every size, or searches become long.
edit('src/translate/jit.c',
('#define CODE_MB_DEFAULT 256 ','#define CODE_MB_DEFAULT 1024 '),
('#define TABLE_BITS 22 ','#define TABLE_BITS 24 '),
('#define TABLE_MAX (TABLE_SIZE / 8 * 7)','#define TABLE_MAX (TABLE_SIZE / 4 * 3)'),
('static uint8_t *cache, *cache_ptr, *cache_end;\n','''static uint8_t *cache, *cache_ptr, *cache_end;
static uint8_t *cache_stop;            /* code memory is made up to here; the rest up to cache_end is only reserved (no access) */
#define CODE_PIECE ((size_t)64 << 20)
'''),
('/* n bytes, 16-aligned, or NULL if the code space cannot hold them */\nstatic uint8_t *cache_space(size_t n)\n{\n','''/* jit_lock held: make the next piece code memory, large enough for n bytes in one region (a write may not cross two). What is
 * left of the piece before stays unused: the cache is only carved upward. */
static void rmap_room(void);
static bool cache_more(size_t n)
{
    size_t want = (n + CODE_PIECE - 1) / CODE_PIECE * CODE_PIECE, left = (size_t)(cache_end - cache_stop);
    if (!cache_stop || !left || n > left) return false;
    if (want > left) want = left;
    if (minherit(cache_stop, want, VM_INHERIT_COPY) || mprotect(cache_stop, want, PROT_READ | PROT_WRITE)) return false;   /* a fork child has every region */
    if (!hao_wx_region(cache_stop, want)) { mprotect(cache_stop, want, PROT_NONE); return false; }
    cache_ptr = cache_stop;
    cache_stop += want;
    rmap_room();
    return true;
}

/* n bytes, 16-aligned, or NULL if the code space cannot hold them */
static uint8_t *cache_space(size_t n)
{
'''),
('    if (p > cache_end || (size_t)(cache_end - p) < n) return NULL;\n    return p;','''    if (p > cache_stop || (size_t)(cache_stop - p) < n) return cache_more(n) ? cache_ptr : NULL;
    return p;'''),
('    cache_ptr = p + ((n + 15) & ~(size_t)15);\n    if (cache_ptr > cache_end) cache_ptr = cache_end;','    cache_ptr = p + ((n + 15) & ~(size_t)15);\n    if (cache_ptr > cache_stop) cache_ptr = cache_stop;'),
('    if (p > cache_end || (size_t)(cache_end - p) < MAX_BLOCK_BYTES) return NULL;\n    *avail = (size_t)(cache_end - p);','''    if (p > cache_stop || (size_t)(cache_stop - p) < MAX_BLOCK_BYTES) {
        if (!cache_more(MAX_BLOCK_BYTES)) return NULL;
        p = cache_ptr;
    }
    *avail = (size_t)(cache_stop - p);'''),
('    cache_ptr = start + ((len + 15) & ~(size_t)15);\n    if (cache_ptr > cache_end) cache_ptr = cache_end;','    cache_ptr = start + ((len + 15) & ~(size_t)15);\n    if (cache_ptr > cache_stop) cache_ptr = cache_stop;'),
('        if (a < wx_reg[i].x + wx_reg[i].size && a + n > wx_reg[i].x) return true;\n','        if (a < wx_reg[i].x + wx_reg[i].size && a + n > wx_reg[i].x) return true;\n    if (cache && a < (uint64_t)(uintptr_t)cache_end && a + n > (uint64_t)(uintptr_t)cache) return true;\n'),
('    thunk_tab = (uint64_t *)(void *)(cache + size);\n','''    /* fork takes 0.17 ms for each MB of MAP_JIT memory, used or not (45 ms for the 256 MB there were): a child does not inherit what is only reserved */
    size_t first = size > fixed + CODE_PIECE ? fixed + CODE_PIECE : size;
    if (first < size && mprotect(cache + first, size - first, PROT_NONE)) first = size;
    if (first < size) minherit(cache + first, size - first, VM_INHERIT_NONE);
    cache_stop = cache + first;
    thunk_tab = (uint64_t *)(void *)(cache + size);
'''),
('    if (!hao_wx_region(cache, size)) {   /* W^X from here on */','''    rmap_room();
    if (!hao_wx_region(cache, first)) {   /* W^X from here on */'''),
('        cache = cache_ptr = cache_end = NULL;','        cache = cache_ptr = cache_end = cache_stop = NULL;'),
('static uint32_t rmap_n, rmap_cap;\n','''static uint32_t rmap_n, rmap_cap;
/* jit_lock held, or jit_once: the list of blocks has room for as much code memory as is made; the rest is only reserved */
static void rmap_room(void)
{
    uint32_t cap = (uint32_t)((size_t)(cache_stop - cache) / 16);
    if (rmap && cap > rmap_cap && !mprotect(rmap, (size_t)cap * sizeof *rmap, PROT_READ | PROT_WRITE)) rmap_cap = cap;
}
'''),
('    rmap_cap = (uint32_t)(size / 16);\n    rmap = mmap(NULL, (size_t)rmap_cap * sizeof *rmap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);\n    if (rmap == MAP_FAILED) rmap = NULL;   /* rmap_add warns once */\n',
'''    rmap = mmap(NULL, size / 16 * sizeof *rmap, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (rmap == MAP_FAILED) rmap = NULL;   /* rmap_add warns once */
'''))

# --- ARM's multiply-and-add in one instruction (games, sound, pictures): hao/fused.inc. A processor without FMA3 keeps hao's way.
(out/'src/translate/fused.inc').write_text((Path(__file__).resolve().parent/'fused.inc').read_text())
edit('include/hao/cpufeat.h',('(HAO_CPU_AES | HAO_CPU_PCLMUL)\n','(HAO_CPU_AES | HAO_CPU_PCLMUL | HAO_CPU_FMA)\n'))
name=' int idx, int Q, uint32_t insn, uint64_t pc)\n{\n    bool scalar = BIT(insn, 28);\n    bool three'
edit('src/translate/jit.c',
('static void t_vfp_fma(tctx *t, bool sub, unsigned rd, unsigned rn, unsigned rm,'+name,'static void t_vfp_fma_sse2(tctx *t, bool sub, unsigned rd, unsigned rn, unsigned rm,'+name),
('static void t_vfp_fma64(tctx *t, bool sub, unsigned rd, unsigned rn, unsigned rm, int idx, uint32_t insn, uint64_t pc)\n{\n','static void t_vfp_fma64_sse2(tctx *t, bool sub, unsigned rd, unsigned rn, unsigned rm, int idx, uint32_t insn, uint64_t pc)\n{\n'),
('/* The half path keeps input vectors in xmm8-10,','#include "fused.inc"\n\n/* The half path keeps input vectors in xmm8-10,'))

# --- zeros. A result of zero went to the interpreter when hao could not tell an exact zero from one that was too small. MXCSR tells: "underflow" was
# raised by this instruction, or not. Games run with "too small becomes zero" (FZ) on, where ARM raises only UFC and Intel UFC and IXC: once both are
# raised (they stay raised until a program clears them) there is no difference left. Cyberpunk: 97% of what was refused.
edit('src/translate/jit.c',
('/* The interpreter helper for an instruction a native translation declined','''/* A branch if this instruction raised "underflow" in MXCSR; not if it and "inexact" were raised before (MXCSR_SLOT holds that state). Clobbers
 * xmm a and b, rax and rcx. The caller has seen that every lane it could not admit is a zero. */
static size_t vfp_newly_small(tctx *t, int a, int b)
{
    x_stmxcsr(&t->b, xm(RSP, 4));
    x_movd_ld(&t->b, a, MXCSR_SLOT);
    vconst(t, b, 0x30, false);
    x_sse_rr(&t->b, 0x66, 0xDB, 0, a, b); x_sse_rr(&t->b, 0x66, 0x76, 0, a, b);
    x_movd_ld(&t->b, b, xm(RSP, 4));
    x_sse_rr(&t->b, 0x66, 0xDF, 0, a, b);
    vconst(t, b, 0x10, false);
    x_sse_rr(&t->b, 0x66, 0xDB, 0, a, b);
    x_sse_rr(&t->b, 0x66, 0x7E, 0, a, RCX);
    return jrcxnz32(t);
}

/* The interpreter helper for an instruction a native translation declined'''),
('''        size_t restore = jrcxnz32(t);
        x_patch32(&t->b, x_jmp32(&t->b), store);
        x_patch32(&t->b, restore, xb_len(&t->b));
''','''        size_t inexact = jrcxnz32(t);
        x_patch32(&t->b, x_jmp32(&t->b), store);
        x_patch32(&t->b, inexact, xb_len(&t->b));
        P(0x6F, 8, 2); P(0xDB, 8, 6); P(0x76, 8, 5); P(0xDF, 8, 3);   /* declined lanes that are not zero */
        x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 8);
        size_t restore = jrcxnz32(t), small = vfp_newly_small(t, 3, 8);
        x_patch32(&t->b, x_jmp32(&t->b), store);
        x_patch32(&t->b, restore, xb_len(&t->b));
        x_patch32(&t->b, small, xb_len(&t->b));
'''),
('''    size_t restore = jrcxnz32(t);
    if ((i & 0xFFE0FC00) == 0x1E208800) {''','''    size_t restore = jrcxnz32(t), commit = xb_len(&t->b);
    if ((i & 0xFFE0FC00) == 0x1E208800) {'''),
('''    fp_store(t, rd, 0);                                         /* scalar loads cleared inactive lanes */
    size_t done = x_jmp32(&t->b);
    x_patch32(&t->b, restore, xb_len(&t->b)); x_ldmxcsr(&t->b, MXCSR_SLOT);
''','''    fp_store(t, rd, 0);                                         /* scalar loads cleared inactive lanes */
    size_t done = x_jmp32(&t->b);
    x_patch32(&t->b, restore, xb_len(&t->b));
    P(0x6F, 2, 0); P(0xDB, 2, dbl ? 10 : 6);
    if (dbl) P38(0x29, 2, 12); else P(0x76, 2, 5);
    P(0xDF, 2, 4);
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 2);
    size_t other = jrcxnz32(t), small = vfp_newly_small(t, 2, 3);
    x_patch32(&t->b, x_jmp32(&t->b), commit);
    x_patch32(&t->b, other, xb_len(&t->b)); x_patch32(&t->b, small, xb_len(&t->b));
    x_ldmxcsr(&t->b, MXCSR_SLOT);
'''),
('''    size_t restore = jrcxnz32(t);
    vfp_trim(t, 0, bytes); vst(t, rd, 0, 1);
    size_t done = x_jmp32(&t->b);
    x_patch32(&t->b, restore, xb_len(&t->b)); x_ldmxcsr(&t->b, MXCSR_SLOT);
''','''    size_t restore = jrcxnz32(t), commit = xb_len(&t->b);
    vfp_trim(t, 0, bytes); vst(t, rd, 0, 1);
    size_t done = x_jmp32(&t->b);
    x_patch32(&t->b, restore, xb_len(&t->b));
    P(0x6F, 3, 0); P(0xDB, 3, dbl ? 10 : 6);
    if (dbl) P38(0x29, 3, 12); else P(0x76, 3, 5);
    P(0xDF, 3, 2);
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 3);
    size_t other = jrcxnz32(t), small = vfp_newly_small(t, 2, 3);
    x_patch32(&t->b, x_jmp32(&t->b), commit);
    x_patch32(&t->b, other, xb_len(&t->b)); x_patch32(&t->b, small, xb_len(&t->b));
    x_ldmxcsr(&t->b, MXCSR_SLOT);
'''))

# --- code a program writes over must be reached through the table, which is what gets corrected: no direct jump into it from a program's own code either (found by GPT).
edit('src/translate/jit.c',
('        if (!next || (site & 3) || hao_is_trap(exits[k].target) ||\n','        if (!next || (site & 3) || hao_is_trap(exits[k].target) || !hao_image_for_code(exits[k].target) ||\n'),
('              !(site & 3) && site >= (uintptr_t)cache && site <= (uintptr_t)cache_end - 4;\n','              !(site & 3) && site >= (uintptr_t)cache && site <= (uintptr_t)cache_end - 4 && hao_image_for_code(c->pc);\n'))

# --- messages between objects ([a b]), the commonest call of every Mac program. Each left the translated code, went round the main loop and came
# back; it now takes the way native functions already have. And two things were worked out again each time although a method's description settles
# them: how a short result is widened, and which arguments can be blocks at all.
edit('include/hao/runtime.h',
('uint8_t *const *hao_trap_base_slot(void);','extern void (*const hao_msgsend_trap)(hao_thread *t, uint64_t kind);   /* objc.c trap_msgsend: may run from translated code */\nuint8_t *const *hao_trap_base_slot(void);'),
('void hao_thunk_native_blocks(hao_thread *t);','void hao_thunk_native_blocks(hao_thread *t);\nvoid hao_thunk_native_blocks_in(hao_thread *t, unsigned slots);   /* of x0-x7 only those whose bit is set */'))
edit('src/bridge/abi/blocks.c',('void hao_thunk_native_blocks(hao_thread *t)\n{\n    hao_swift_objects_args(t);\n    if (!enabled()) return;\n    for (int k = 0; k < 8; k++) prepare_arg(t, t->cpu.x[k]);\n}\n','''void hao_thunk_native_blocks_in(hao_thread *t, unsigned slots)
{
    hao_swift_objects_args(t);
    if (!enabled()) return;
    for (unsigned m = slots & 0xff; m; m &= m - 1) {
        uint64_t a = t->cpu.x[__builtin_ctz(m)];
        if (a && !(a & 7)) prepare_arg_in(t, a, hao_guest_range_maybe(a));
    }
}
void hao_thunk_native_blocks(hao_thread *t) { hao_thunk_native_blocks_in(t, 0xff); }
'''))
edit('src/bridge/abi/objc.c',
('    uint8_t va_list_arg, va_g, va_f;\n','    uint8_t va_list_arg, va_g, va_f;\n    uint8_t scan;               /* the slots x0-x7 that can hold a block (msg_scan) */\n    char narrow;                /* hao_narrowret_kind_for_enc */\n'),
('/* The record\'s facts for a message msgsend has not found a record for,','''/* the end of one type of an encoding (NULL: not understood) */
static const char *msg_type_end(const char *p)
{
    while (*p && strchr("rnNoORVA", *p)) p++;
    if (*p == '^') return msg_type_end(p + 1);
    if (*p == '@') {
        p++;
        if (*p == '"') { p = strchr(p + 1, '"'); return p ? p + 1 : NULL; }
        if (*p == '?') p++;
        return *p == '<' ? NULL : p;
    }
    if (*p && strchr("{([", *p)) {
        int depth = 0;
        for (; *p; p++) {
            if (*p == '"') { p = strchr(p + 1, '"'); if (!p) return NULL; }
            else if (strchr("{([", *p)) depth++;
            else if (strchr("})]", *p) && !--depth) return p + 1;
        }
        return NULL;
    }
    return *p ? p + 1 : NULL;
}
/* Which of x0-x7 can hold a block, by the method's encoding. The receiver always; not the selector, a number shorter than a pointer, or a slot
 * behind the last argument. More arguments than declared can only follow an object or a pointer (stringWithFormat:): then every later slot stays. */
static uint8_t msg_scan(const char *enc)
{
    if (!enc) return 0xff;
    unsigned slots = 0, k = 0;
    char last = 0;
    for (const char *p = enc, *end; *p; p = end) {
        end = msg_type_end(p);
        if (!end || end == p) return 0xff;
        while (*p && strchr("rnNoORVA", *p)) p++;
        char ty = *p;
        while (*end >= '0' && *end <= '9') end++;             /* the argument's place on the stack */
        if (p == enc || !last) {                                 /* the result */
            if (strchr("{([", ty)) return 0xff;
            last = 'v';
            continue;
        }
        if (strchr("{([bDTtj?", ty)) return 0xff;               /* not one register each */
        last = ty;
        if (ty == 'f' || ty == 'd') continue;
        if (k < 8 && !strchr("cCsSiIB:", ty)) slots |= 1u << k;
        k++;
    }
    if (k < 2) return 0xff;
    if (k > 2 && strchr("@*^#", last)) for (; k < 8; k++) slots |= 1u << k;
    return (uint8_t)(slots | 1);
}

/* The record\'s facts for a message msgsend has not found a record for,'''),
('    r->va_list_arg = (uint8_t)va_list_arg(r->enc);\n','    r->va_list_arg = (uint8_t)va_list_arg(r->enc);\n    r->scan = r->va_list_arg || r->va_candidate ? 0xff : msg_scan(r->enc);\n    r->narrow = hao_narrowret_kind_for_enc(r->enc);\n'),
('    hao_thunk_native_blocks(t);                 /* guest blocks passed as arguments */\n    /* argument conversions','    hao_thunk_native_blocks_in(t, r && !r->varsniff ? r->scan : 0xff);   /* guest blocks passed as arguments */\n    /* argument conversions'),
('    if (HAO_PERF_ON) hao_perf_to(HAO_PERF_T(t), pw);\n    msgsend_result(c, enc);\n    hao_objc_enum_result(c, enum_result);\n','''    if (HAO_PERF_ON) hao_perf_to(HAO_PERF_T(t), pw);
    if (r->narrow) c->x[0] = hao_narrowret_extend(c->x[0], r->narrow);
    else if (enc && enc[0] == '@' && enc[1] == '?' && c->x[0]) hao_note_native_block(c->x[0]);
    hao_objc_enum_result(c, enum_result);
'''),
('/* class_addMethod, class_replaceMethod and method_setImplementation with a\n','void (*const hao_msgsend_trap)(hao_thread *t, uint64_t kind) = trap_msgsend;\n\n/* class_addMethod, class_replaceMethod and method_setImplementation with a\n'))
edit('src/loader/runtime.c',
('    if (pc == HAO_RETURN_MAGIC || !seg || !ncache_get(t, pc, &target, &x1, &plan)) return 2;\n','''    if (pc == HAO_RETURN_MAGIC || !seg) return 2;
    bool message = pc - (uint64_t)(uintptr_t)trap_base < HAO_TRAP_BYTES;
    if (message) {                       /* a trap: a message is sent from here (native_step takes it as run_loop's would), others leave */
        if (traps[(pc - (uint64_t)(uintptr_t)trap_base) / 16].fn != hao_msgsend_trap) return 2;
        target = pc; x1 = 0; plan = NULL;
    } else if (!ncache_get(t, pc, &target, &x1, &plan)) return 2;
'''),
('    c->pc = target;\n    seg->nc_hit = true;\n    seg->nc_plan = plan;\n    seg->nc_target = target;\n    seg->nc_key = 0;\n    bool raw','    c->pc = target;\n    seg->nc_hit = !message;\n    seg->nc_plan = plan;\n    seg->nc_target = target;\n    seg->nc_key = 0;\n    bool raw'))
trap='''    x_mov_ri(&b, RCX, (uint64_t)(uintptr_t)hao_trap_base_slot());%s
    x_mov_rr(&b, 1, RDI, RAX);
    x_alu_rm(&b, XSUB, 1, RDI, xm(RCX, 0));
    x_alu_ri(&b, XCMP, 1, RDI, (int32_t)HAO_TRAP_BYTES);
    size_t %s = x_jcc8(&b, XCC_B);
'''
edit('src/translate/jit.c',
(trap%(' /* a trap (a message send, ...): run_loop\'s */','trap'),''),(trap%('','ftrap'),''),
('    x_patch8(&b, trap, xb_len(&b));\n',''),('    x_patch8(&b, ftrap, xb_len(&b));\n',''))

# --- holding and releasing objects. The forms that take the object in another register (objc_retain_x19: every newer ARM program, Swift too) are traps
# as messages are, and run from translated code the same way.
edit('include/hao/runtime.h',('extern void (*const hao_msgsend_trap)(hao_thread *t, uint64_t kind); ','extern void (*const hao_regvar_trap)(hao_thread *t, uint64_t k);        /* regvar.c trap_regvar: the same */\nextern void (*const hao_msgsend_trap)(hao_thread *t, uint64_t kind); '))
edit('src/bridge/abi/regvar.c',('/* every name this trap answers,','void (*const hao_regvar_trap)(hao_thread *t, uint64_t k) = trap_regvar;\n\n/* every name this trap answers,'))
edit('src/loader/runtime.c',
('        if (traps[(pc - (uint64_t)(uintptr_t)trap_base) / 16].fn != hao_msgsend_trap) return 2;\n','''        hao_trap_fn fn = traps[(pc - (uint64_t)(uintptr_t)trap_base) / 16].fn;
        if (fn != hao_msgsend_trap && fn != hao_regvar_trap) return 2;
'''))

# An argument these functions (and a message) take is an object, never a stray number: one look at its first word tells whether it is a block, and
# everything else needs no conversion at all.
edit('src/bridge/abi/blocks.c',('static void prepare_arg(hao_thread *t, uint64_t a) { prepare_arg_in(t, a, true); }\n','''static void prepare_arg(hao_thread *t, uint64_t a) { prepare_arg_in(t, a, true); }
/* a: an object, nil or a tagged pointer. Not a block: nothing in it for native code to call */
bool hao_object_plain(uint64_t a) { return !a || (a & 7) || !is_block_isa(*(const uint64_t *)(uintptr_t)a); }
'''))
edit('include/hao/runtime.h',('void hao_thunk_native_blocks(hao_thread *t);','bool hao_object_plain(uint64_t a);                               /* an object (or nil) that is no block */\nvoid hao_thunk_native_blocks(hao_thread *t);'))
edit('include/hao/bridge.h',('    uint8_t raw;                      /* a Swift','    uint8_t objraw;                   /* Blade: as raw; 1: when x0 is an object but no block, 2: always (bridge.c object_mask) */\n    uint8_t raw;                      /* a Swift'))
edit('src/bridge/abi/regvar.c',('    hao_thunk_native_args_mask(t, 0x1, false);       /*','    if (hao_object_plain(obj)) hao_swift_objects_args(t);\n    else hao_thunk_native_args_mask(t, 0x1, false);  /*'))
edit('src/bridge/abi/objc.c',('hao_thunk_native_blocks_in(t, r && !r->varsniff ? r->scan : 0xff);','hao_thunk_native_blocks_in(t, (r && !r->varsniff ? r->scan : 0xffu) & (hao_object_plain(c->x[0]) ? 0xfeu : 0xffu));'))
edit('src/loader/runtime.c',('    bool raw = plan && plan->raw &&','    bool raw = plan && (plan->raw || plan->objraw == 2 || (plan->objraw && hao_object_plain(c->x[0]))) && !x1 && !plan->redirect &&'))

# --- instructions that always went to the interpreter: locks of older ARM programs (LDXR/STXR and forms), averages of bytes and words (video),
# a prefetch with a register offset.
edit('src/translate/jit.c',
('    if ((i & 0x3FA00000) != 0x08800000) return false;\n','''    if ((i & 0x3FA00000) == 0x08000000) {
        /* LD(A)XR, ST(L)XR as the interpreter has them: the load notes address, value and size, the store is a compare-and-swap with that note */
        unsigned rs = BITS(i, 20, 16);
        const int32_t at = offsetof(hao_cpu, excl_addr), val = offsetof(hao_cpu, excl_val), sz = offsetof(hao_cpu, excl_size);
        _Static_assert(offsetof(hao_cpu, excl_pair) == offsetof(hao_cpu, excl_size) + 4, "size and pair are written together");
        if (L) {
            ldx(t, RAX, rn, 1, true);
            x_mov_ld(&t->b, bytes, RDX, xm(RAX, 0));
            x_mov_st(&t->b, 8, xm(RBX, at), RAX);
            x_mov_st(&t->b, 8, xm(RBX, val), RDX);
            x_mov_ri(&t->b, RCX, (uint64_t)bytes);
            x_mov_st(&t->b, 8, xm(RBX, sz), RCX);
            stx(t, rt, RDX, false);
            return true;
        }
        fl_clobber(t);
        ldx(t, RDX, rt, 1, false);
        ldx(t, RCX, rn, 1, true);
        x_mov_ld(&t->b, 8, RAX, xm(RBX, sz));
        x_alu_ri(&t->b, XCMP, 1, RAX, bytes);                     /* this size, and not a pair */
        size_t none = x_jcc32(&t->b, XCC_NE);
        x_alu_rm(&t->b, XCMP, 1, RCX, xm(RBX, at));
        size_t elsewhere = x_jcc32(&t->b, XCC_NE);
        x_mov_ld(&t->b, 8, RAX, xm(RBX, val));
        x_lock_cmpxchg(&t->b, bytes, xm(RCX, 0), RDX);
        size_t changed = x_jcc32(&t->b, XCC_NE);
        x_mov_ri(&t->b, RDX, 0);
        size_t done = x_jmp32(&t->b);
        x_patch32(&t->b, none, xb_len(&t->b)); x_patch32(&t->b, elsewhere, xb_len(&t->b)); x_patch32(&t->b, changed, xb_len(&t->b));
        x_mov_ri(&t->b, RDX, 1);
        x_patch32(&t->b, done, xb_len(&t->b));
        x_mov_ri(&t->b, RAX, 0);
        x_mov_st(&t->b, 4, xm(RBX, sz), RAX);
        stx(t, rs, RDX, false);
        return true;
    }
    if ((i & 0x3FA00000) != 0x08800000) return false;
'''),
('    if ((i & 0xFFFFF0FF) == 0xD50330DF) return true;                 /* ISB */\n','''    if ((i & 0xFFFFF0FF) == 0xD50330DF) return true;                 /* ISB */
    if ((i & 0xFFFFF0FF) == 0xD503305F) {                            /* CLREX */
        x_mov_ri(&t->b, RAX, 0);
        x_mov_st(&t->b, 4, xm(RBX, offsetof(hao_cpu, excl_size)), RAX);
        return true;
    }
'''),
('                    return BIT(i, 24) || (!BIT(i, 21) && BITS(i, 11, 10) == 0);\n','                    return BIT(i, 24) || (!BIT(i, 21) && BITS(i, 11, 10) == 0) || (BIT(i, 21) && BITS(i, 11, 10) == 2 && BIT(i, 14));\n'),
('    if (op == 1 || op == 5) { t_simd_satadd(t, i, false); return true; }\n','''    if (op == 1 || op == 5) { t_simd_satadd(t, i, false); return true; }
    if (op == 0 || op == 2 || op == 4) {                         /* S/UHADD, S/URHADD, S/UHSUB */
        if (size == 3) return false;
        vld(t, 0, rn); vld(t, 1, rm);
        if (size == 2) {
            P(0x6F, 2, 0); P(0xEF, 2, 1);                        /* n ^ m */
            if (op == 4) {                                       /* ((n ^ m) >> 1) - (~n & m): halves of what differs, less the borrow */
                P(0xDF, 0, 1); P(0x6F, 1, 0);                    /* ~n & m */
                x_sse_shift_ri(&t->b, 0x72, U ? 2 : 4, 2, 1);
                P(0xFA, 2, 1); P(0x6F, 0, 2);
            } else {
                P(op ? 0xEB : 0xDB, 0, 1);                       /* n | m less, n & m plus half of what differs */
                x_sse_shift_ri(&t->b, 0x72, U ? 2 : 4, 2, 1);
                P(op ? 0xFA : 0xFE, 0, 2);
            }
        } else {                                                 /* PAVG is (n + m + 1) >> 1 of unsigned lanes */
            uint64_t top = size ? 0x8000800080008000ull : 0x8080808080808080ull;
            uint8_t avg = size ? 0xE3 : 0xE0;
            if (!U) { vconst(t, 3, top, true); P(0xEF, 0, 3); P(0xEF, 1, 3); }
            if (op == 4) {
                vnot(t, 1, 2); P(avg, 0, 1);                     /* (n + 255 - m + 1) >> 1 = ((n - m) >> 1) + 128 */
                vconst(t, 3, top, true); P(0xEF, 0, 3);
            } else {
                if (op == 0) { P(0x6F, 2, 0); P(0xEF, 2, 1); vconst(t, 4, size ? 0x0001000100010001ull : 0x0101010101010101ull, true); P(0xDB, 2, 4); }
                P(avg, 0, 1);
                if (op == 0) P(psub[size], 0, 2);                /* rounded down */
                if (!U) P(0xEF, 0, 3);
            }
        }
        vst(t, rd, 0, Q);
        return true;
    }
'''))

# --- the short way for small functions of Apple's libraries. Every call from ARM code goes through a guard, a check of all arguments for ARM code
# and the conversions for Swift, blocks and packed arguments: 40 ns, where the function itself takes 2. The functions listed here take at most six
# whole numbers or pointers to data and four floating-point numbers, give back one, and never call back, throw or keep an address of code.
edit('include/hao/bridge.h',('    uint8_t swiftfn;                  /* 1: bound','    uint8_t leaf;                     /* Blade: a listed small C function (bridge.c leaf_name): called straight, nothing to convert or guard */\n    uint8_t swiftfn;                  /* 1: bound'))
edit('src/bridge/abi/bridge.c',('static void make_plan(hao_plan *p,','''/* The runtime's functions for objects and their few arguments: which of x0-x7 can be a block (an object can). The others hold whatever the caller had
 * there, and all sixteen places were searched for code at each call. -1: not one of them. */
static int object_mask(const char *gname)
{
    static const struct { const char *name; uint8_t mask; } f[] = {
        {"_objc_retain", 1}, {"_objc_release", 1}, {"_objc_autorelease", 1}, {"_objc_autoreleaseReturnValue", 1}, {"_objc_retainAutoreleaseReturnValue", 1},
        {"_objc_retainAutorelease", 1}, {"_objc_retainAutoreleasedReturnValue", 1}, {"_objc_unsafeClaimAutoreleasedReturnValue", 1},
        {"_objc_claimAutoreleasedReturnValue", 1}, {"_objc_storeStrong", 2}, {"_objc_storeWeak", 2}, {"_objc_initWeak", 2}, {"_objc_initWeakOrNil", 2},
        {"_objc_loadWeakRetained", 0}, {"_objc_loadWeak", 0}, {"_objc_destroyWeak", 0}, {"_objc_copyWeak", 0}, {"_objc_moveWeak", 0},
        {"_objc_alloc", 0}, {"_objc_alloc_init", 0}, {"_objc_allocWithZone", 0}, {"_objc_opt_new", 0}, {"_objc_opt_class", 1}, {"_objc_opt_self", 1},
        {"_objc_opt_isKindOfClass", 1}, {"_objc_opt_respondsToSelector", 1}, {"_objc_autoreleasePoolPush", 0}, {"_objc_autoreleasePoolPop", 0},
        {"_objc_sync_enter", 1}, {"_objc_sync_exit", 1}, {"_object_getClass", 1}, {"_CFRetain", 1}, {"_CFRelease", 1}, {"_CFGetTypeID", 1},
        {"_swift_unknownObjectRetain", 1}, {"_swift_unknownObjectRelease", 1}, {"_swift_allocObject", 0},
    };
    for (size_t k = 0; gname && k < sizeof f / sizeof *f; k++) if (!strcmp(gname, f[k].name)) return f[k].mask;
    return -1;
}
static int leaf_cmp(const void *a, const void *b) { return strcmp(a, *(const char *const *)b); }
static bool leaf_name(const char *gname)
{
    static const char *const names[] = {   /* sorted (strcmp) */
        "__bzero", "__error", "__exp10", "__exp10f",
        "acos", "acosf", "asin", "asinf", "atan", "atan2", "atan2f", "atanf", "atoi", "atol", "atoll", "bcmp", "bcopy", "bzero",
        "calloc", "cbrt", "cbrtf", "ceil", "ceilf", "clock_gettime_nsec_np", "cos", "cosf", "cosh", "coshf",
        "dispatch_semaphore_signal", "erf", "erff", "exp", "exp2", "exp2f", "expf", "expm1", "expm1f", "floor", "floorf", "fmax", "fmaxf", "fmin", "fminf",
        "fmod", "fmodf", "free", "frexp", "frexpf", "getpid", "hypot", "hypotf", "ldexp", "ldexpf", "llround", "llroundf", "log", "log10", "log10f",
        "log1p", "log1pf", "log2", "log2f", "logf", "lrint", "lrintf", "lround", "lroundf", "mach_absolute_time", "mach_continuous_time", "malloc",
        "malloc_size", "memchr", "memcmp", "memcpy", "memmem", "memmove", "memset", "memset_pattern16", "memset_pattern4", "memset_pattern8", "modf", "modff",
        "nearbyint", "nearbyintf", "os_unfair_lock_lock", "os_unfair_lock_unlock", "posix_memalign", "pow", "powf",
        "pthread_getspecific", "pthread_mutex_lock", "pthread_mutex_unlock", "pthread_rwlock_rdlock", "pthread_rwlock_unlock", "pthread_rwlock_wrlock",
        "pthread_self", "realloc", "rint", "rintf", "round", "roundf", "sin", "sinf", "sinh", "sinhf", "sqrt", "sqrtf", "stpcpy", "strcasecmp", "strcat",
        "strchr", "strcmp", "strcpy", "strcspn", "strlcat", "strlcpy", "strlen", "strncasecmp", "strncat", "strncmp", "strncpy", "strnlen", "strpbrk",
        "strrchr", "strspn", "strstr", "strtod", "strtof", "strtol", "strtoll", "strtoul", "strtoull", "tan", "tanf", "tanh", "tanhf", "trunc", "truncf", "wcslen",
    };
    char n[40];
    if (!gname || *gname != '_') return false;
    gname++;
    if (!strncmp(gname, "_platform_", 10)) {   /* the processor's variant: _platform_strlen$VARIANT$Haswell; not its semaphores and such */
        gname += 10;
        if (strncmp(gname, "str", 3) && strncmp(gname, "mem", 3) && strncmp(gname, "bzero", 5)) return false;
    }
    size_t len = strcspn(gname, "$");
    if (!len || len >= sizeof n) return false;
    memcpy(n, gname, len);
    n[len] = 0;
    return bsearch(n, names, sizeof names / sizeof *names, sizeof *names, leaf_cmp) != NULL;
}
static void make_plan(hao_plan *p,'''),
('    if (p->cls == HAO_BR_UNKNOWN && !p->kind && !(p->flags & HAO_PLAN_SWIFTASYNC) && gname && !strncmp(gname, "_$s", 3))\n        p->kind = HAO_KIND_SITEPACK;\n','''    if (p->cls == HAO_BR_UNKNOWN && !p->kind && !(p->flags & HAO_PLAN_SWIFTASYNC) && gname && !strncmp(gname, "_$s", 3))
        p->kind = HAO_KIND_SITEPACK;
    int objects = p->cls != HAO_BR_REFUSED && !p->thunk_guest && !p->swiftcall ? object_mask(gname) : -1;
    if (objects >= 0) {
        p->argmask = (uint16_t)((p->flags & HAO_PLAN_MASKED ? p->argmask : HAO_BR_SCAN_ALL) & objects);
        p->flags |= HAO_PLAN_MASKED;
        /* give back a whole register or nothing, and none that could be a new block */
        static const char *const whole[] = {"_objc_retain", "_objc_release", "_objc_autorelease", "_objc_autoreleaseReturnValue", "_objc_retainAutoreleaseReturnValue",
            "_objc_retainAutorelease", "_objc_retainAutoreleasedReturnValue", "_objc_unsafeClaimAutoreleasedReturnValue", "_objc_claimAutoreleasedReturnValue",
            "_objc_opt_class", "_objc_opt_self", "_CFRetain", "_CFRelease", "_swift_unknownObjectRetain", "_swift_unknownObjectRelease",
            "_objc_alloc", "_objc_alloc_init", "_objc_allocWithZone", "_objc_opt_new", "_objc_autoreleasePoolPush", "_objc_autoreleasePoolPop", "_objc_destroyWeak", "_swift_allocObject"};
        for (size_t k = 0; !p->kind && k < sizeof whole / sizeof *whole; k++) if (!strcmp(gname, whole[k])) p->objraw = objects ? 1 : 2;
    }
    p->leaf = (!p->kind || p->kind == 'A') && p->cls != HAO_BR_REFUSED && !p->thunk_guest && !p->swiftcall && !p->swift_enum && leaf_name(gname);
'''))
edit('src/bridge/abi/bridge_x86_64.S',('''/* uint64_t hao_eh_guard_pad(void): address''','''/* void hao_leaf_call(uint64_t fn, hao_cpu *c): a small C function (hao_plan.leaf): x0-x5, v0-v3 in; x0, v0 out */
    .globl _hao_leaf_call
    .p2align 4
_hao_leaf_call:
    .cfi_startproc
    pushq %rbp
    .cfi_def_cfa_offset 16
    .cfi_offset %rbp, -16
    movq  %rsp, %rbp
    .cfi_def_cfa_register %rbp
    pushq %rbx
    pushq %rax
    .cfi_offset %rbx, -24
    movq  %rsi, %rbx
    movq  %rdi, %rax
    movsd CPU_V(0)(%rbx), %xmm0
    movsd CPU_V(1)(%rbx), %xmm1
    movsd CPU_V(2)(%rbx), %xmm2
    movsd CPU_V(3)(%rbx), %xmm3
    movq  CPU_X(0)(%rbx), %rdi
    movq  CPU_X(1)(%rbx), %rsi
    movq  CPU_X(2)(%rbx), %rdx
    movq  CPU_X(3)(%rbx), %rcx
    movq  CPU_X(4)(%rbx), %r8
    movq  CPU_X(5)(%rbx), %r9
    callq *%rax
    cmpb  $0, _hao_vzeroupper(%rip)
    je    1f
    vzeroupper
1:  movq  %rax, CPU_X(0)(%rbx)
    movups %xmm0, CPU_V(0)(%rbx)
    addq  $8, %rsp
    popq  %rbx
    popq  %rbp
    retq
    .cfi_endproc

/* uint64_t hao_eh_guard_pad(void): address'''))
edit('src/loader/runtime.c',('static inline __attribute__((always_inline)) int native_from_code(hao_cpu *c)\n','void hao_leaf_call(uint64_t fn, hao_cpu *c);\nstatic inline __attribute__((always_inline)) int native_from_code(hao_cpu *c)\n'),
('''    if (x1) c->x[1] = x1;
    c->pc = target;
    seg->nc_hit = !message;
    seg->nc_plan = plan;
    seg->nc_target = target;
    seg->nc_key = 0;
''','''    if (plan && plan->leaf && !x1 && !plan->redirect && !__builtin_expect(hao_bridge_counting, 0) && hao_verbose <= 2 &&
        !__builtin_expect(hao_opt.metadata_count, 0)) {
        uint64_t outer = t->native_target;
        c->pc = t->native_target = target;
        t->native_calls++;
        hao_leaf_call(target, c);
        t->native_target = outer;
        c->pc = c->x[30];
        c->host_scratch[HAO_SCRATCH_IN_GUEST] = 1;
        return c->pc == HAO_RETURN_MAGIC;
    }
    if (x1) c->x[1] = x1;
    c->pc = target;
    seg->nc_hit = !message;
    seg->nc_plan = plan;
    seg->nc_target = target;
    seg->nc_key = 0;
'''))
# --- USB sticks and SSDs with FAT or exFAT. macOS 27.3.1's disk service (diskarbitrationd, ARM only) opens them through FSKit, whose mount never ends on our kernel: its lifs driver
# is an older macOS's. The kernel has Apple's own msdos and exfat drivers; the service takes them when these two feature flags are off (DASupport.m, Apple's source). macOS reads its
# flags from a table made at start-up, which outside Apple does not follow /Library/Preferences/FeatureFlags. So a program we translate hears "off" for these two and the truth for all others.
edit('src/loader/runtime.c',('static bool native_sym(void *h, const char *name, bool flat, uint64_t *addr)\n{\n','''static bool (*feature_real)(const char *domain, const char *feature);
static bool feature_enabled(const char *domain, const char *feature)
{
    if (domain && feature && ((!strcmp(domain, "DiskArbitration") && !strcmp(feature, "FSKitModulesProbe")) ||
                              (!strcmp(domain, "FSKit") && !strcmp(feature, "msdosUseFSKitModule")))) return false;
    return feature_real(domain, feature);
}

static bool native_sym(void *h, const char *name, bool flat, uint64_t *addr)
{
'''),
('    if (!p) return false;\n    if (hao_ffi_native(name, p, addr)) {\n','    if (!p) return false;\n    if (!strcmp(name, "__os_feature_enabled_impl") && p != (void *)feature_enabled) { feature_real = p; p = feature_enabled; }\n    if (hao_ffi_native(name, p, addr)) {\n'))

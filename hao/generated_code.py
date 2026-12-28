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
# an architecture, so macOS's own helpers still see the real machine in hw.machine, hw.cputype and hw.optional.arm64. (Programs from elsewhere: see "What an ARM program is told" below.)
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
        "___mb_cur_max", "___runetype", "___tolower", "___toupper", "__bzero", "__cospi", "__cospif", "__error", "__exp10", "__exp10f", "__maskrune", "__mb_cur_max",
        "__memccpy_chk", "__memcpy_chk", "__memmove_chk", "__memset_chk", "__runetype", "__sincos", "__sincosf", "__sinpi", "__sinpif", "__stpcpy_chk", "__stpncpy_chk",
        "__strcat_chk", "__strcpy_chk", "__strlcat_chk", "__strlcpy_chk", "__strncat_chk", "__strncpy_chk", "__tanpi", "__tanpif", "__tolower", "__toupper", "acos",
        "acosf", "acosh", "acoshf", "aligned_alloc", "arc4random", "arc4random_buf", "arc4random_uniform", "asin", "asinf", "asinh", "asinhf", "atan", "atan2", "atan2f",
        "atanf", "atanh", "atanhf", "atof", "atoi", "atol", "atoll", "bcmp", "bcopy", "btowc", "bzero", "calloc", "cbrt", "cbrtf", "ceil", "ceilf", "clock",
        "clock_gettime", "clock_gettime_nsec_np", "copysign", "copysignf", "cos", "cosf", "cosh", "coshf", "digittoint", "dispatch_semaphore_signal", "drand48",
        "erand48", "erf", "erfc", "erfcf", "erff", "exp", "exp2", "exp2f", "expf", "expm1", "expm1f", "fabs", "fabsf", "fdim", "fdimf", "ffs", "ffsl", "ffsll", "floor",
        "floorf", "fls", "flsl", "flsll", "fma", "fmaf", "fmax", "fmaxf", "fmin", "fminf", "fmod", "fmodf", "free", "frexp", "frexpf", "getegid", "getenv", "geteuid",
        "getgid", "getpid", "getppid", "gettimeofday", "getuid", "gmtime_r", "hypot", "hypotf", "ilogb", "ilogbf", "index", "isalnum", "isalpha", "isblank", "iscntrl",
        "isdigit", "isgraph", "islower", "isprint", "ispunct", "isspace", "isupper", "iswalnum", "iswalpha", "iswblank", "iswcntrl", "iswctype", "iswdigit", "iswgraph",
        "iswlower", "iswprint", "iswpunct", "iswspace", "iswupper", "iswxdigit", "isxdigit", "j0", "j1", "ldexp", "ldexpf", "lgamma", "lgamma_r", "lgammaf", "llrint",
        "llrintf", "llround", "llroundf", "log", "log10", "log10f", "log1p", "log1pf", "log2", "log2f", "logb", "logbf", "logf", "lrand48", "lrint", "lrintf", "lround",
        "lroundf", "mach_absolute_time", "mach_approximate_time", "mach_continuous_approximate_time", "mach_continuous_time", "malloc", "malloc_good_size", "malloc_size",
        "mblen", "mbrlen", "mbrtowc", "mbrtowc_l", "mbsinit", "mbsnrtowcs", "mbsrtowcs", "mbstowcs", "mbtowc", "memccpy", "memchr", "memcmp", "memcpy", "memmem",
        "memmove", "memrchr", "memset", "memset_pattern16", "memset_pattern4", "memset_pattern8", "memset_s", "modf", "modff", "mrand48", "nearbyint", "nearbyintf",
        "nextafter", "nextafterf", "os_unfair_lock_assert_owner", "os_unfair_lock_lock", "os_unfair_lock_lock_with_options", "os_unfair_lock_unlock", "posix_memalign",
        "pow", "powf", "pthread_cond_broadcast", "pthread_cond_signal", "pthread_equal", "pthread_getspecific", "pthread_mach_thread_np", "pthread_main_np",
        "pthread_mutex_destroy", "pthread_mutex_init", "pthread_mutex_lock", "pthread_mutex_trylock", "pthread_mutex_unlock", "pthread_rwlock_rdlock",
        "pthread_rwlock_tryrdlock", "pthread_rwlock_trywrlock", "pthread_rwlock_unlock", "pthread_rwlock_wrlock", "pthread_self", "pthread_setspecific",
        "pthread_threadid_np", "rand", "rand_r", "random", "realloc", "remainder", "remainderf", "remquo", "remquof", "rindex", "rint", "rintf", "round", "roundf",
        "scalbln", "scalblnf", "scalbn", "scalbnf", "sched_yield", "sin", "sinf", "sinh", "sinhf", "sqrt", "sqrtf", "srand", "srand48", "srandom", "stpcpy", "stpncpy",
        "strcasecmp", "strcasecmp_l", "strcasestr", "strcat", "strchr", "strcmp", "strcoll", "strcoll_l", "strcpy", "strcspn", "strdup", "strerror_r", "strlcat",
        "strlcpy", "strlen", "strncasecmp", "strncasecmp_l", "strncat", "strncmp", "strncpy", "strndup", "strnlen", "strnstr", "strpbrk", "strrchr", "strsep", "strspn",
        "strstr", "strtod", "strtod_l", "strtof", "strtof_l", "strtoimax", "strtok", "strtok_r", "strtol", "strtol_l", "strtoll", "strtoll_l", "strtoul", "strtoul_l",
        "strtoull", "strtoull_l", "strtoumax", "strxfrm", "strxfrm_l", "tan", "tanf", "tanh", "tanhf", "tgamma", "tgammaf", "time", "timegm", "timingsafe_bcmp",
        "tolower", "toupper", "towlower", "towupper", "trunc", "truncf", "valloc", "wcrtomb", "wcrtomb_l", "wcscasecmp", "wcscat", "wcschr", "wcscmp", "wcscoll",
        "wcscpy", "wcscspn", "wcslcat", "wcslcpy", "wcslen", "wcsncasecmp", "wcsncat", "wcsncmp", "wcsncpy", "wcsnlen", "wcsnrtombs", "wcspbrk", "wcsrchr", "wcsrtombs",
        "wcsspn", "wcsstr", "wcstod", "wcstol", "wcstoll", "wcstombs", "wcstoul", "wcstoull", "wcswidth", "wcsxfrm", "wctob", "wctomb", "wctype", "wcwidth", "wmemchr",
        "wmemcmp", "wmemcpy", "wmemmove", "wmemset", "y0", "y1",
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
# --- Chromium's programs (Antigravity and every other Electron app, 26 December) bring their own memory allocator, guest code with a lock that must not be taken twice by one thread. When it
# calls the lock's function while it holds that lock, our name lookup must not allocate: the note for dlerror was made with calloc on every thread's first lookup, and a lookup that fails makes
# dyld write an error text. Every helper process died of it ("Trying to recursively lock an os_unfair_lock"). So: no note without an error, its memory from the kernel, and no question to
# dyld for a name that no loaded library has.
edit('src/loader/native_bundle_identity.c',
('#include <string.h>\n','#include <string.h>\n#include <sys/mman.h>\n'),
('static void error_init(void) { pthread_key_create(&error_key, free); }\nstatic struct error_state *error_state(void)\n','static void error_free(void *s) { munmap(s, sizeof(struct error_state)); }\nstatic void error_init(void) { pthread_key_create(&error_key, error_free); }\nstatic struct error_state *error_state(bool make)\n'),
('    if (!s) { s = calloc(1, sizeof *s); if (s) pthread_setspecific(error_key, s); }\n','''    if (!s && make) {
        s = mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (s == MAP_FAILED) return NULL;
        pthread_setspecific(error_key, s);
    }
'''),
('    struct error_state *s = error_state();\n    if (s) { s->pending','    struct error_state *s = error_state(text != NULL);\n    if (s) { s->pending'),
('        struct error_state *s = error_state();\n        if (s && s->pending)','        struct error_state *s = error_state(false);\n        if (s && s->pending)'))
edit('src/loader/runtime.c',('''    void *v = dlsym(RTLD_DEFAULT, name);
    if (v) __atomic_store_n(site, v, __ATOMIC_RELAXED);
    else if (!hao_native_exported(name)) __atomic_store_n(none, g, __ATOMIC_RELAXED);
''','''    void *v = NULL;
    if (!hao_native_exported(name)) __atomic_store_n(none, g, __ATOMIC_RELAXED);
    else if ((v = dlsym(RTLD_DEFAULT, name))) __atomic_store_n(site, v, __ATOMIC_RELAXED);
'''))
# --- A thread that blocks SIGSEGV and SIGBUS and then calls the app's ARM code spins for ever: that call arrives as a fault, and macOS runs a fault again whose signal is blocked. Mesa blocks
# every signal while it makes a thread (u_thread.c), and Chromium takes pthread_create over: Antigravity's main program and its graphics helper each lost whole cores to it, and their Metal
# device never came. So those two stay open when an Intel library blocks signals. What the app itself asks for (it comes through libhao) and libhao's own calls are unchanged.
edit('src/loader/process_identity.c',
('typedef void (*mask_hook_t)(int blocked);\n','typedef void (*mask_hook_t)(int blocked);\nstatic void libhao_find(const void *fn);\n'),
('static bool sync_masked(const sigset_t *m) {','''static uintptr_t libhao_lo, libhao_hi;
static void libhao_find(const void *fn)
{
    Dl_info d;
    unsigned long size = 0;
    if (!fn || !dladdr(fn, &d) || !d.dli_fbase || !getsegmentdata((const struct mach_header_64 *)d.dli_fbase, "__TEXT", &size)) return;
    libhao_hi = (uintptr_t)d.dli_fbase + size;
    __atomic_store_n(&libhao_lo, (uintptr_t)d.dli_fbase, __ATOMIC_RELEASE);
}
/* the set an Intel library may block: *room, or set itself */
static const sigset_t *open_faults(int how, const sigset_t *set, sigset_t *room, const void *from)
{
    uintptr_t lo = __atomic_load_n(&libhao_lo, __ATOMIC_ACQUIRE), at = (uintptr_t)from;
    if (!set || !lo || (at >= lo && at < libhao_hi) || (how != SIG_BLOCK && how != SIG_SETMASK)) return set;
    *room = *set & ~(sigset_t)(sigmask(SIGSEGV) | sigmask(SIGBUS));
    return room;
}

static bool sync_masked(const sigset_t *m) {'''),
('    atomic_store(&handler_hook, hfn);\n    atomic_store(&mask_hook, fn);\n','    atomic_store(&handler_hook, hfn);\n    atomic_store(&mask_hook, fn);\n    libhao_find((const void *)fn);\n'),
('    sigset_t s, o;\n    if (set) s = *set;   /* oset may be set */\n','    sigset_t s, o, open;\n    set = open_faults(how, set, &open, __builtin_return_address(0));\n    if (set) s = *set;   /* oset may be set */\n'),
('    sigset_t s, o;\n    if (set) s = *set;\n    int r = sigprocmask(','    sigset_t s, o, open;\n    set = open_faults(how, set, &open, __builtin_return_address(0));\n    if (set) s = *set;\n    int r = sigprocmask('))
# --- Prepared translations for programs that do not say where their functions start. Electron's 200 MB framework (every Electron app) has no LC_FUNCTION_STARTS, so nothing at all was
# prepared and each of an app's 7 to 9 processes translated the same code again at every start. The starts are found from the code itself: what follows a jump, return or trap, and every
# target of a call. A program too large for one file keeps what fits (learned addresses first) in place of nothing.
edit('src/translate/jit.c',('''    for (size_t k = im->nfstarts; k-- > 0;) PUSH(im->fstarts[k]);
''','''    if (!im->nfstarts) {
        for (int r = im->ncode; r-- > 0;) {
            const uint64_t lo = (im->code_lo[r] + 3) & ~3ull, hi = im->code_hi[r] & ~3ull;
            for (uint64_t a = hi; a > lo + 4;) {   /* highest first: taken in address order */
                a -= 4;
                uint32_t before, w;
                memcpy(&w, (const void *)(uintptr_t)a, 4);
                if (!w || w == 0xd503201f) continue;
                memcpy(&before, (const void *)(uintptr_t)(a - 4), 4);
                bool begins = !before || before == 0xd503201f || (before & 0xfc000000) == 0x14000000 ||
                              (before & 0xfffffc1f) == 0xd65f0000 || (before & 0xfffffc1f) == 0xd61f0000 ||
                              (before & 0xffe0001f) == 0xd4200000 || (before & 0xfffffbff) == 0xd65f0bff;
                if (begins) PUSH(a);
                if ((w & 0xfc000000) == 0x94000000) {
                    int64_t to = (int64_t)(int32_t)(w << 6) >> 4;
                    PUSH(a + (uint64_t)to);
                }
                if (oom) goto oom;
            }
        }
    }
    for (size_t k = im->nfstarts; k-- > 0;) PUSH(im->fstarts[k]);
'''),
('''    while (nwork) {
        uint64_t pc = work[--nwork];
        uint32_t insns[MAX_BLOCK_INSNS];
''','''    const size_t most = im->nfstarts ? SIZE_MAX : (size_t)AOT_SWEEP_MB << 20;
    while (nwork) {
        if (xb_len(&t.b) + 24 * nents > most) {
            fprintf(stderr, "hao-aot: %s: %zu starts left out, the file is full\\n", im->path, nwork);
            break;
        }
        uint64_t pc = work[--nwork];
        uint32_t insns[MAX_BLOCK_INSNS];
'''),
('static int aot_generate(hao_image *im,','#define AOT_SWEEP_MB 1600   /* code, block and link records: under HAO_AOT_MAX_FILE */\nstatic int aot_generate(hao_image *im,'))
# Test builds only (tools/hao_build.py with HAO_EXTRA=-DBLADE_TEST_AOT="/a/folder"): prepared translations are read from a folder of ours too. Never in a build that ships.
edit('src/aot/aot_policy.c',('''    snprintf(out[k].path, sizeof out[k].path, "%s", HAO_AOT_SYS_DIR);
    out[k].kind = HAO_AOT_SYS;
''','''#ifdef BLADE_TEST_AOT
    snprintf(out[k].path, sizeof out[k].path, "%s", BLADE_TEST_AOT);
    out[k].kind = HAO_AOT_EXPLICIT;
#else
    snprintf(out[k].path, sizeof out[k].path, "%s", HAO_AOT_SYS_DIR);
    out[k].kind = HAO_AOT_SYS;
#endif
'''))
# --- Large prepared files load at once. Every process read a whole file to check it (656 MB for Antigravity's language server) and sorted an index of millions of entries, for seconds at
# every start. The sorted index is now part of the file and shared by all, and a file in the system's own folder (only root can write there; the job that makes the files checks each one whole)
# is not read through again. A file may be larger than 1 GB: Electron needs it.
edit('include/hao/aot.h',('#define HAO_AOT_VERSION 10','#define HAO_AOT_VERSION 11   /* v11: hdr | ents | links | by[nblocks] (block indices by guest_off) | code */'),
('#define HAO_AOT_MAX_FILE (1024ull << 20)','#define HAO_AOT_MAX_FILE (1800ull << 20)'),
('    const uint8_t *code_id;\n    uint64_t cpu;\n','    const uint8_t *code_id;\n    uint64_t cpu;\n    bool sealed;             /* from a folder only root writes: its payload is not read through */\n'),
('    const hao_aot_link *links;\n    const uint8_t *code;','    const hao_aot_link *links;\n    const uint32_t *by;\n    const uint8_t *code;'))
edit('src/aot/aot_policy.c',('links_sz = (uint64_t)h.nlinks * sizeof(hao_aot_link);\n','links_sz = (uint64_t)h.nlinks * sizeof(hao_aot_link), by_sz = (uint64_t)h.nblocks * 4;\n'),
('__builtin_add_overflow(total, links_sz, &total) ||\n','__builtin_add_overflow(total, links_sz, &total) || __builtin_add_overflow(total, by_sz, &total) ||\n'),
('    if (hao_aot_file_hash(b, size) != h.payload_hash) REJ("payload hash mismatch");\n','    if (!x->sealed && hao_aot_file_hash(b, size) != h.payload_hash) REJ("payload hash mismatch");\n'),
('    const uint8_t *code = payload + ents_sz + links_sz;\n    for (uint32_t k = 0; k < h.nblocks; k++) {','''    const uint32_t *by = (const uint32_t *)(const void *)(payload + ents_sz + links_sz);
    const uint8_t *code = payload + ents_sz + links_sz + by_sz;
    for (uint32_t k = 0; k < h.nblocks && !x->sealed; k++) {
        if (by[k] >= h.nblocks || (k && ents[by[k]].guest_off <= ents[by[k - 1]].guest_off)) REJ("block index %u out of order", k);
    }
    for (uint32_t k = 0; k < h.nblocks && !x->sealed; k++) {'''),
('    for (uint32_t k = 0; k < h.nlinks; k++) {\n        uint64_t s = links[k].site;','    for (uint32_t k = 0; k < h.nlinks && !x->sealed; k++) {\n        uint64_t s = links[k].site;'),
('    for (uint64_t k = 0, prev = 0; k < nl; k++) {','    for (uint64_t k = 0, prev = 0; k < nl && !x->sealed; k++) {'),
('v->links = links; v->code = code;','v->links = links; v->by = by; v->code = code;'))
edit('src/translate/jit.c',('#define CODE_MB_MAX 1024 ','#define CODE_MB_MAX 1900 '),('#define CODE_MB_DEFAULT 1024 ','#define CODE_MB_DEFAULT 1900 '),
('    const size_t maxbuf = (size_t)1 << 30;','    const size_t maxbuf = (size_t)1600 << 20;'),
('    uint32_t *by_guest;        /*','    const uint32_t *by_guest;  /*'),
('''    uint32_t *by = malloc((size_t)nb * sizeof *by);
    uint8_t *filled = calloc(nb, 1);
    if (!z || !by || !filled) { free(z); free(by); free(filled); snprintf(why, n, "out of memory for its index"); return false; }
    for (uint32_t k = 0; k < nb; k++) by[k] = k;
    qsort_r(by, nb, sizeof *by, (void *)v->ents, aot_cmp_guest);
''','''    const uint32_t *by = v->by;   /* in the file, which stays mapped */
    uint8_t *filled = calloc(nb, 1);
    if (!z || !filled) { free(z); free(filled); snprintf(why, n, "out of memory for its index"); return false; }
'''),
('        free(by); free(filled); free(z);','        free(filled); free(z);'),
('static bool aot_lazy_ok(const hao_aot_view *v)\n{','static bool aot_lazy_ok(const hao_aot_view *v, bool sealed)\n{'),
('    for (uint32_t k = 0; k < nl; k++) {\n        const hao_aot_link *l = &v->links[k];\n        if ((uint64_t)l->site + 4 > cs','    for (uint32_t k = 0; k < nl && !sealed; k++) {\n        const hao_aot_link *l = &v->links[k];\n        if ((uint64_t)l->site + 4 > cs'),
('mapped && aot_lazy_ok(&v);','mapped && aot_lazy_ok(&v, x.sealed);'),
('        bool mapped = true;\n        uint8_t *buf = aot_map_file(fd, fsz);\n','''        bool mapped = true;
        uint8_t *buf = aot_map_file(fd, fsz);
#ifdef BLADE_TEST_AOT
        x.sealed = buf != NULL;
#else
        x.sealed = buf && dirs[d].kind == HAO_AOT_SYS_RO && st.st_uid == 0;
#endif
'''),
('    h.file_size = sizeof h + nents * sizeof *ents + nl * sizeof *links + h.code_size;','    h.file_size = sizeof h + nents * (sizeof *ents + 4) + nl * sizeof *links + h.code_size;'),
('    memcpy(q, links, nl * sizeof *links); q += nl * sizeof *links;\n','    memcpy(q, links, nl * sizeof *links); q += nl * sizeof *links;\n    for (size_t e = 0; e < nents; e++, q += 4) { uint32_t i = (uint32_t)sorted[e]; memcpy(q, &i, 4); }\n'))
# --- The allocator of Chromium programs: hao/zone.inc.
(out/'src/bridge/abi/zone.inc').write_text((Path(__file__).resolve().parent/'zone.inc').read_text())
edit('src/bridge/abi/ioreg.c',('static const char *const names[] = {\n    "_IORegistryEntryCreateCFProperty"','#include "zone.inc"\n\nstatic const char *const names[] = {\n    "_IORegistryEntryCreateCFProperty"'))
edit('src/bridge/abi/interpose.c',('    {hao_ioreg_interpose, hao_ioreg_interpose_names},\n','    {hao_ioreg_interpose, hao_ioreg_interpose_names},\n    {hao_zone_interpose, hao_zone_interpose_names},\n'),
('extern bool hao_objc_interpose(const char *, uint64_t *);\n','extern bool hao_objc_interpose(const char *, uint64_t *);\nextern bool hao_zone_interpose(const char *, uint64_t *);\nextern void hao_zone_interpose_names(hao_name_fn cb, void *ctx);\n'))
# --- FJCVTZS, ARM's instruction for JavaScript numbers (double to a wrapped 32-bit integer): nearly every calculation of a script uses it, and each took a call into the interpreter (40 ns).
# CVTTSD2SI answers for results that fit, with ARM's exception flags; a larger number up to 2^95 is wrapped with integer shifts, with the invalid flag that CVTTSD2SI raised. NaN, infinity, a flushed
# denormal and the smallest integer go to the interpreter as before. Z says the result is the operand exactly (and not -0). tests/jcvt.c compares both ways.
edit('src/translate/jit.c',('''    if ((i & 0x7F3EFC00) == 0x1E380000) {            /* FCVTZS / FCVTZU (scalar, integer) */
''','''    if ((i & 0xFFFFFC00) == 0x1E7E0000) { fp_jcvt_z(t, i, pc); return true; }
    if ((i & 0x7F3EFC00) == 0x1E380000) {            /* FCVTZS / FCVTZU (scalar, integer) */
'''),
('''static void fp_to_int_z(tctx *t, uint32_t i, uint64_t pc)
{''','''static void fp_jcvt_z(tctx *t, uint32_t i, uint64_t pc)
{
    unsigned rd = BITS(i, 4, 0), rn = BITS(i, 9, 5);
    bool flags = t->live_out[t->idx];
    fl_clobber(t);
    fp_load(t, 0, rn, 1);
    x_sse_rr(&t->b, 0xF2, 0x2C, 0, RAX, 0);                    /* cvttsd2si eax: IE as IOC, PE as IXC */
    x_alu_ri(&t->b, XCMP, 0, RAX, 1);
    size_t large = x_jcc32(&t->b, XCC_O);                      /* the integer indefinite */
    x_test_rr(&t->b, 0, RAX, RAX);
    size_t nonzero = x_jcc8(&t->b, XCC_NE);
    x_mov_ld(&t->b, 8, RCX, VR(rn));
    x_alu_rr(&t->b, XADD, 1, RCX, RCX);
    size_t zero = x_jcc8(&t->b, XCC_E);
    x_shift_ri(&t->b, XSHR, 1, RCX, 53);
    size_t denormal = x_jcc32(&t->b, XCC_E);
    x_patch8(&t->b, nonzero, xb_len(&t->b));
    x_patch8(&t->b, zero, xb_len(&t->b));
    if (flags) {
        x_sse_rr(&t->b, 0x66, 0xEF, 0, 1, 1);
        x_sse_rr(&t->b, 0xF2, 0x2A, 0, 1, RAX);                /* cvtsi2sd xmm1, eax: exact */
        xb_u8(&t->b, 0x66); xb_u8(&t->b, 0x48); xb_u8(&t->b, 0x0F); xb_u8(&t->b, 0x7E); xb_u8(&t->b, 0xCA);   /* movq rdx, xmm1 */
        x_alu_rm(&t->b, XCMP, 1, RDX, VR(rn));
        x_setcc(&t->b, XCC_E, RDX);
        x_movzx8_rr(&t->b, RDX, RDX);
        x_shift_ri(&t->b, XSHL, 0, RDX, 14);                   /* HAO_FL_ZF */
        x_lea(&t->b, 0, RDX, xm(RDX, HAO_FL_BASE | HAO_FL_CF));   /* N = C = V = 0 */
        x_mov_st(&t->b, 8, FLAGS, RDX);
    }
    size_t store = x_jmp32(&t->b);

    x_patch32(&t->b, large, xb_len(&t->b));
    x_mov_ld(&t->b, 8, RSI, VR(rn));
    x_mov_rr(&t->b, 1, RCX, RSI);
    x_alu_rr(&t->b, XADD, 1, RCX, RCX);
    x_shift_ri(&t->b, XSHR, 1, RCX, 53);
    x_alu_ri(&t->b, XSUB, 0, RCX, 1075 - 21);                  /* from 2^31 on */
    x_alu_ri(&t->b, XCMP, 0, RCX, 63);
    size_t special = x_jcc32(&t->b, XCC_A);
    x_mov_rr(&t->b, 1, RAX, RSI);
    x_shift_ri(&t->b, XSHL, 1, RAX, 12);
    x_shift_ri(&t->b, XSHR, 1, RAX, 12);
    x_mov_ri(&t->b, RDX, 1ull << 52);
    x_alu_rr(&t->b, XXOR, 1, RAX, RDX);   /* the bit is clear */
    x_shift_cl(&t->b, XSHL, 1, RAX);
    x_shift_ri(&t->b, XSHR, 1, RAX, 21);                       /* the low 32 bits: the magnitude, truncated */
    x_shift_ri(&t->b, XSAR, 1, RSI, 63);
    x_alu_rr(&t->b, XXOR, 0, RAX, RSI);
    x_alu_rr(&t->b, XSUB, 0, RAX, RSI);
    x_alu_ri(&t->b, XCMP, 0, RAX, 1);
    size_t least = x_jcc32(&t->b, XCC_O);                      /* perhaps -2^31 itself, which fits */
    if (flags) x_mov_mi(&t->b, 8, FLAGS, HAO_FL_BASE | HAO_FL_CF);
    x_patch32(&t->b, store, xb_len(&t->b));
    stx(t, rd, RAX, false);
    size_t done = x_jmp32(&t->b);
    x_patch32(&t->b, denormal, xb_len(&t->b));
    x_patch32(&t->b, special, xb_len(&t->b));
    x_patch32(&t->b, least, xb_len(&t->b));
    helper(t, i, pc, true);
    if (!t->dry) st_helper--;                                  /* counted as native */
    x_patch32(&t->b, done, xb_len(&t->b));
}
static void fp_to_int_z(tctx *t, uint32_t i, uint64_t pc)
{'''))
# The same for what the program itself blocks: Node.js (every Electron app) blocks all signals, makes a thread and puts them back. That thread's first instruction is ARM code, so it faulted for
# ever: one core lost from the first second, and the thread never ran. SIGSEGV and SIGBUS now stay open for the program's calls too; what it asked for is kept per thread and given back
# when it reads its mask. libhao's own short critical sections block them as before. tests/arm_masked_thread.c.
edit('src/loader/process_identity.c',('static uintptr_t libhao_lo, libhao_hi;\n','static uintptr_t libhao_lo, libhao_hi, guest_call;   /* guest_call: hao_native_call, from which the program calls */\nstatic pthread_key_t wish_key;\n'),
('    libhao_hi = (uintptr_t)d.dli_fbase + size;\n','''    libhao_hi = (uintptr_t)d.dli_fbase + size;
    uintptr_t g = (uintptr_t)dlsym(RTLD_DEFAULT, "hao_native_call");
    if (g >= (uintptr_t)d.dli_fbase && g < libhao_hi && pthread_key_create(&wish_key, NULL) == 0) guest_call = g;
'''),
('/* the set an Intel library may block: *room, or set itself */\n','''/* The program's own call? Its fault signals as it last set them: 1 SIGSEGV, 2 SIGBUS */
static bool guest_caller(const void *from)
{
    uintptr_t at = (uintptr_t)from;
    return __atomic_load_n(&libhao_lo, __ATOMIC_ACQUIRE) && guest_call && at >= guest_call && at - guest_call < 0x400;
}
static unsigned fault_bits(const sigset_t *m) { return (sigismember(m, SIGSEGV) == 1 ? 1u : 0) | (sigismember(m, SIGBUS) == 1 ? 2u : 0); }
static void wish_answer(int how, const sigset_t *asked, sigset_t *oset)
{
    unsigned was = (unsigned)(uintptr_t)pthread_getspecific(wish_key), now = was;
    if (oset) *oset |= (sigset_t)((was & 1 ? sigmask(SIGSEGV) : 0) | (was & 2 ? sigmask(SIGBUS) : 0));
    if (!asked) return;
    unsigned a = fault_bits(asked);
    now = how == SIG_BLOCK ? was | a : how == SIG_UNBLOCK ? was & ~a : a;
    if (now != was) pthread_setspecific(wish_key, (void *)(uintptr_t)now);
}
/* the set an Intel library or the program may block: *room, or set itself */
'''),
('    if (!set || !lo || (at >= lo && at < libhao_hi) ||','    if (!set || !lo || (at >= lo && at < libhao_hi && !guest_caller(from)) ||'),
('''    sigset_t s, o, open;
    set = open_faults(how, set, &open, __builtin_return_address(0));
    if (set) s = *set;   /* oset may be set */
''','''    sigset_t s, o, open, asked;
    const bool guest = guest_caller(__builtin_return_address(0)), sets = set != NULL;
    if (set) asked = *set;
    set = open_faults(how, set, &open, __builtin_return_address(0));
    if (set) s = *set;   /* oset may be set */
'''),
('''    int r = pthread_sigmask(how, set, oset ? oset : &o);
    if (r == 0 && set) mask_note(how, &s, oset ? oset : &o);
''','''    int r = pthread_sigmask(how, set, oset ? oset : &o);
    if (r == 0 && set) mask_note(how, &s, oset ? oset : &o);
    if (r == 0 && guest) wish_answer(how, sets ? &asked : NULL, oset);
'''),
('''    sigset_t s, o, open;
    set = open_faults(how, set, &open, __builtin_return_address(0));
    if (set) s = *set;
''','''    sigset_t s, o, open, asked;
    const bool guest = guest_caller(__builtin_return_address(0)), sets = set != NULL;
    if (set) asked = *set;
    set = open_faults(how, set, &open, __builtin_return_address(0));
    if (set) s = *set;
'''),
('''    int r = sigprocmask(how, set, oset ? oset : &o);
    if (r == 0 && set) mask_note(how, &s, oset ? oset : &o);
''','''    int r = sigprocmask(how, set, oset ? oset : &o);
    if (r == 0 && set) mask_note(how, &s, oset ? oset : &o);
    if (r == 0 && guest) wish_answer(how, sets ? &asked : NULL, oset);
'''))
# --- Prepared code is run where it lies. It was copied into each process piece by piece as it was first reached (27 us a piece, 100000 pieces in one of Antigravity's page programs, each time
# with a write mapping made and removed), and every process kept its own copy. The file's code now starts on a page of its own, and a file from the system's own folder is mapped executable over
# the space kept for it in the code cache: nothing is copied, links are whole from the start, and all processes share the pages. The first page (the image's address) stays a private one.
# Refused by a program with library validation, and not for a file with Swift literals, which are filled in per process: those are copied as before.
edit('src/aot/aot_policy.c',('by_sz = (uint64_t)h.nblocks * 4;\n','by_sz = (uint64_t)h.nblocks * 4;\n    by_sz += -(sizeof h + ents_sz + links_sz + by_sz) & 4095;   /* the code starts on a page */\n'))
edit('src/translate/jit.c',('    uint8_t *filled;           /* per block:','    bool direct;               /* the file itself is mapped executable: every block is there */\n    uint8_t *filled;           /* per block:'),
('static bool aot_lazy_install(hao_image *im, const hao_aot_view *v, const uint8_t *file, uint64_t file_size, char *why, size_t n)','static bool aot_lazy_install(hao_image *im, const hao_aot_view *v, const uint8_t *file, uint64_t file_size, int fd, char *why, size_t n)'),
('nb, v->hdr->nlinks, by, filled};','nb, v->hdr->nlinks, by, false, filled};'),
('cache_full, __ATOMIC_ACQUIRE)) code = cache_alloc((size_t)z->cs);\n','''cache_full, __ATOMIC_ACQUIRE)) code = cache_alloc((size_t)z->cs + (fd >= 0 ? 2 * WX_PAGE : 0));
    if (code && fd >= 0) {
        const uint64_t at = (uint64_t)(v->code - file);
        code = (uint8_t *)(((uintptr_t)code + WX_PAGE - 1) & ~(uintptr_t)(WX_PAGE - 1));
        z->direct = z->cs > WX_PAGE && !v->nlits && !(at & (WX_PAGE - 1)) && v->ents[0].code_off >= WX_PAGE && !wx_rosetta &&
                    mmap(code + WX_PAGE, (size_t)z->cs - WX_PAGE, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_FIXED, fd, (off_t)(at + WX_PAGE)) == code + WX_PAGE;
    }
'''),
('    if (!z->filled[i] && !aot_lazy_fill(z, i)) return NULL;','    if (!z->direct && !z->filled[i] && !aot_lazy_fill(z, i)) return NULL;'),
('    if (!z) return false;\n    bool handled = false;\n','    if (!z) return false;\n    if (z->direct) return true;      /* its links are whole; what the file does not have is reached through the dispatcher */\n    bool handled = false;\n'),
('        if (!__atomic_load_n(&z->filled[lo], __ATOMIC_ACQUIRE)) return false;','        if (!z->direct && !__atomic_load_n(&z->filled[lo], __ATOMIC_ACQUIRE)) return false;'),
('        close(fd);\n        if (!buf) { aot_reject(dirs[d].path, name, st.st_size','        if (!buf) close(fd);\n        if (!buf) { aot_reject(dirs[d].path, name, st.st_size'),
('        if (r != 0) { aot_free_all(buf, fsz); aot_reject(dirs[d].path, name, why); continue; }\n','        if (r != 0) { close(fd); aot_free_all(buf, fsz); aot_reject(dirs[d].path, name, why); continue; }\n'),
('            aot_free_all(buf, fsz);\n            __atomic_fetch_add(&st_aot_rejected','            close(fd);\n            aot_free_all(buf, fsz);\n            __atomic_fetch_add(&st_aot_rejected'),
('aot_lazy_install(im, &v, buf, fsz, why, sizeof why) : aot_install(im, &v, why, sizeof why);\n','aot_lazy_install(im, &v, buf, fsz, x.sealed ? fd : -1, why, sizeof why) : aot_install(im, &v, why, sizeof why);\n        close(fd);\n'),
('lazy ? ", each block copied in when it first runs" : "");','lazy ? im->aot_lazy && ((aot_lazy *)im->aot_lazy)->direct ? ", run where it lies" : ", each block copied in when it first runs" : "");'),
('    t.mapped_text = mapped;\n    if (mapped) {','    t.mapped_text = mapped;\n    if (!mapped) while (xb_len(&t.b) < WX_PAGE) x_int3(&t.b);   /* the first page is written to at load */\n    if (mapped) {'),
('    h.file_size = sizeof h + nents * (sizeof *ents + 4) + nl * sizeof *links + h.code_size;','    const size_t pad = -(sizeof h + nents * (sizeof *ents + 4) + nl * sizeof *links) & 4095;\n    h.file_size = sizeof h + nents * (sizeof *ents + 4) + nl * sizeof *links + pad + h.code_size;'),
('uint32_t i = (uint32_t)sorted[e]; memcpy(q, &i, 4); }\n','uint32_t i = (uint32_t)sorted[e]; memcpy(q, &i, 4); }\n    memset(q, 0, pad); q += pad;\n'))
# A hardened app (library validation: Antigravity, most apps of known makers) may only map signed files as code. So a prepared file carries an ordinary ad-hoc signature behind its contents, and
# the kernel checks each page against it when the page is first used. It is attached once per file, by the first process that is refused.
edit('src/translate/jit.c',('static bool aot_lazy_install(hao_image *im, const hao_aot_view *v,','''/* The contents' size: what follows is the signature. The whole size where the header does not say */
static uint64_t aot_payload(const uint8_t *buf, uint64_t size)
{
    const hao_aot_hdr *h = (const void *)buf;
    return size > sizeof *h && h->version == HAO_AOT_VERSION && h->file_size > sizeof *h && h->file_size < size ? h->file_size : size;
}
static uint8_t *aot_signature(const uint8_t *file, uint64_t size, uint64_t *off, size_t *len)
{
    static const char ident[] = "blade.aot";
    enum { FIXED = 88, HEAD = 20 };
    const uint64_t limit = (size + 15) & ~15ull, pages = (limit + 4095) / 4096;
    const uint32_t hashes = FIXED + sizeof ident, cd_len = (uint32_t)(hashes + 32 * pages);
    uint8_t *b = calloc(1, HEAD + (size_t)cd_len), *cd = b + HEAD;
    if (!b || limit > UINT32_MAX) { free(b); return NULL; }
#define BE(p, o, v) OSWriteBigInt32(p, o, (uint32_t)(v))
    BE(b, 0, 0xfade0cc0); BE(b, 4, HEAD + cd_len); BE(b, 8, 1); BE(b, 12, 0); BE(b, 16, HEAD);
    BE(cd, 0, 0xfade0c02); BE(cd, 4, cd_len); BE(cd, 8, 0x20400); BE(cd, 12, 2 /* ad hoc */); BE(cd, 16, hashes); BE(cd, 20, FIXED);
    BE(cd, 28, pages); BE(cd, 32, limit); cd[36] = 32; cd[37] = 2 /* SHA-256 */; cd[39] = 12 /* 4 KB */;
#undef BE
    memcpy(cd + FIXED, ident, sizeof ident);
    for (uint64_t k = 0; k < pages; k++) {
        const uint64_t at = 4096 * k, n = limit - at < 4096 ? limit - at : 4096;
        uint8_t last[4096];
        const uint8_t *from = file + at;
        if (at + n > size) { memset(last, 0, sizeof last); memcpy(last, from, (size_t)(size - at)); from = last; }
        CC_SHA256(from, (CC_LONG)n, cd + hashes + 32 * k);
    }
    *off = limit;
    *len = HEAD + (size_t)cd_len;
    return b;
}
static bool aot_map_code(uint8_t *to, size_t n, int fd, uint64_t at, uint64_t sig, uint64_t end)
{
    if (mmap(to, n, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_FIXED, fd, (off_t)at) == (void *)to) return true;
    sig = (sig + 15) & ~15ull;
    if (errno != EPERM || sig >= end) return false;
    fsignatures_t s = {0, (void *)(uintptr_t)sig, (size_t)(end - sig)};
    (void)fcntl(fd, F_ADDFILESIGS_RETURN, &s);
    return mmap(to, n, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_FIXED, fd, (off_t)at) == (void *)to;
}
static bool aot_lazy_install(hao_image *im, const hao_aot_view *v,'''),
('                    mmap(code + WX_PAGE, (size_t)z->cs - WX_PAGE, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_FIXED, fd, (off_t)(at + WX_PAGE)) == code + WX_PAGE;','                    aot_map_code(code + WX_PAGE, (size_t)z->cs - WX_PAGE, fd, at + WX_PAGE, v->hdr->file_size, file_size);'),
('        int r = hao_aot_check(buf, (uint64_t)st.st_size, &x, &v, why, sizeof why);','        int r = hao_aot_check(buf, aot_payload(buf, fsz), &x, &v, why, sizeof why);'),
('                    r = hao_aot_check(buf, (uint64_t)st.st_size, &x, &v, why, sizeof why);','                    r = hao_aot_check(buf, aot_payload(buf, fsz), &x, &v, why, sizeof why);'),
('        int r = hao_aot_check(buf, fsz, &x, &v, w, sizeof w);','        int r = hao_aot_check(buf, aot_payload(buf, fsz), &x, &v, w, sizeof w);'),
('                r = hao_aot_check(buf, fsz, &x, &v, w, sizeof w);','                r = hao_aot_check(buf, aot_payload(buf, fsz), &x, &v, w, sizeof w);'),
('                 : write_all(ofd, file, (size_t)h.file_size)) || fsync(ofd) != 0) cr = -1;','                 : write_all(ofd, file, (size_t)h.file_size)) || !(mapped || aot_write_signature(ofd, file, h.file_size)) || fsync(ofd) != 0) cr = -1;'),
('#define AOT_SWEEP_MB 1600 ','''static bool aot_write_signature(int fd, const uint8_t *file, uint64_t size)
{
    static const uint8_t zero[16];
    uint64_t off;
    size_t len;
    uint8_t *s = aot_signature(file, size, &off, &len);
    bool ok = s && write_all(fd, zero, (size_t)(off - size)) && write_all(fd, s, len);
    free(s);
    return ok;
}
#define AOT_SWEEP_MB 1600 '''))
edit('src/translate/jit.c',('#include <fcntl.h>\n','#include <fcntl.h>\n#include <CommonCrypto/CommonDigest.h>\n'))
# The measuring build (HAO_PERF_BUILD) also names the traps.
edit('src/loader/runtime.c',('static void run_trap(hao_thread *t, uint64_t pc)\n{\n    int k = (int)((pc - (uint64_t)(uintptr_t)trap_base) / 16);\n','''#ifdef HAO_PERF_BUILD
static uint64_t trap_counts[TRAP_SLOTS];
void hao_perf_traps(FILE *f)
{
    for (int n = 0; n < 24; n++) {
        int best = -1;
        uint64_t most = 0;
        for (int k = 0; k < TRAP_SLOTS; k++) if (trap_counts[k] > most) { most = trap_counts[k]; best = k; }
        if (best < 0) return;
        fprintf(f, "hao-perf: trap %10llu  %s\\n", (unsigned long long)most, traps[best].name);
        trap_counts[best] = 0;
    }
}
#endif
static void run_trap(hao_thread *t, uint64_t pc)
{
    int k = (int)((pc - (uint64_t)(uintptr_t)trap_base) / 16);
#ifdef HAO_PERF_BUILD
    if (hao_opt.perf) __atomic_fetch_add(&trap_counts[k], 1, __ATOMIC_RELAXED);
#endif
'''))
edit('src/aot/perf.c',('    unsigned no = ++snapshot_no;\n','    unsigned no = ++snapshot_no;\n    extern void hao_perf_traps(FILE *);\n    hao_perf_traps(f);\n'))
# --- Instructions that went through a helper call (40-200 ns) and have a direct form here: LDAPUR/STLUR (Chromium and V8 are built with them: 16 million in one page's start), SHA-256 (the
# processor's own instructions do the same two rounds, with the state packed another way), UMAXP of bytes (the usual "any match?" of string searches).
edit('include/hao/cpufeat.h',('(HAO_CPU_AES | HAO_CPU_PCLMUL | HAO_CPU_FMA)','(HAO_CPU_AES | HAO_CPU_PCLMUL | HAO_CPU_FMA | HAO_CPU_SHA)'))
edit('src/translate/x86_emit.c',('void x_sse3a_rri(xbuf *b,','''void x_sha_rr(xbuf *b, uint8_t op, int dst, int src)
{
    enc_rr(b, P_NONE, 0, 0, (const uint8_t[]){0x0F, 0x38, op}, 3, dst, src);
}
void x_sse3a_rri(xbuf *b,'''))
edit('src/translate/jit.c',('/* lane compares in every size: pcmpeqq (SSE4.1), pcmpgtq (SSE4.2) */','''void x_sha_rr(xbuf *b, uint8_t op, int dst, int src);
/* SHA256H, SHA256H2: four rounds on {a,b,c,d} and {e,f,g,h}; sha256rnds2 does two on {f,e,b,a} and {h,g,d,c}. SHA256SU0, SU1: sha256msg1, msg2 */
static bool t_sha256(tctx *t, uint32_t i)
{
    unsigned op = BITS(i, 14, 12), rm = BITS(i, 20, 16), rn = BITS(i, 9, 5), rd = BITS(i, 4, 0);
    if (!(t->cpu & HAO_CPU_SHA)) return false;
    if ((i & 0xFFFFFC00) == 0x5E282800) {
        vld(t, 0, rd); vld(t, 1, rn);
        x_sha_rr(&t->b, 0xCC, 0, 1);
    } else if ((i & 0xFFE08C00) == 0x5E000000 && op == 6) {
        vld(t, 1, rm); vld(t, 2, rn); vld(t, 0, rd);
        P(0x6F, 3, 1);
        x_sse3a_rri(&t->b, 0x0F, 3, 2, 4);                       /* palignr: w9..w12 */
        P(0xFE, 0, 3);
        x_sha_rr(&t->b, 0xCD, 0, 1);
    } else if ((i & 0xFFE08C00) == 0x5E000000 && (op == 4 || op == 5)) {
        vld(t, 2, op == 4 ? rd : rn); vld(t, 1, op == 4 ? rn : rd); vld(t, 0, rm);
        x_sse_rri(&t->b, 0x66, 0x70, 2, 2, 0xB1);                /* b a d c */
        x_sse_rri(&t->b, 0x66, 0x70, 1, 1, 0xB1);                /* f e h g */
        P(0x6F, 3, 1);
        P(0x6C, 1, 2);                                           /* f e b a */
        P(0x6D, 3, 2);                                           /* h g d c */
        x_sha_rr(&t->b, 0xCB, 3, 1);
        x_sse_rri(&t->b, 0x66, 0x70, 0, 0, 0x0E);
        x_sha_rr(&t->b, 0xCB, 1, 3);
        P(op == 4 ? 0x6D : 0x6C, 1, 3);
        x_sse_rri(&t->b, 0x66, 0x70, 0, 1, 0xB1);
    } else return false;
    vst(t, rd, 0, 1);
    return true;
}
static bool t_umaxp_b(tctx *t, uint32_t i)
{
    unsigned Q = BIT(i, 30), rm = BITS(i, 20, 16), rn = BITS(i, 9, 5), rd = BITS(i, 4, 0);
    vld(t, 0, rn); vld(t, 1, rm);
    for (int k = 0; k < 2; k++) {
        P(0x6F, 2, k); x_sse_shift_ri(&t->b, 0x71, 2, 2, 8);
        P(0xDE, k, 2);
        x_sse_shift_ri(&t->b, 0x71, 6, k, 8); x_sse_shift_ri(&t->b, 0x71, 2, k, 8);
    }
    P(0x67, 0, 1);
    if (!Q) x_sse_rri(&t->b, 0x66, 0x70, 0, 0, 0x08);
    vst(t, rd, 0, (int)Q);
    return true;
}

/* lane compares in every size: pcmpeqq (SSE4.1), pcmpgtq (SSE4.2) */'''),
('    if ((i & 0xFF3E0C00) == 0x4E280800) return t_aes(t, i);','''    if ((i & 0xFF3E0C00) == 0x4E280800) return t_aes(t, i);
    if ((i & 0xBFE0FC00) == 0x2E20A400) return t_umaxp_b(t, i);'''),
('        else if ((i & 0x3F000000) == 0x08000000) ok = t_ordered(t, i);','''        else if ((i & 0x3F000000) == 0x08000000) ok = t_ordered(t, i);
        else if ((i & 0x3F200C00) == 0x19000000) ok = t_rcpc_unscaled(t, i);'''),
('/* Match a64_fpcr/fpsr_{read,write}, including shared native MXCSR state','''/* LDAPUR, LDAPURS, STLUR: as LDAPR and STLR, with an offset */
static bool t_rcpc_unscaled(tctx *t, uint32_t i)
{
    unsigned size = BITS(i, 31, 30), opc = BITS(i, 23, 22), rt = BITS(i, 4, 0), rn = BITS(i, 9, 5);
    int bytes = 1 << size;
    int32_t off = (int32_t)sext(BITS(i, 20, 12), 9);
    if (opc >= 2 && (size == 3 || (size == 2 && opc == 3))) return false;
    ldx(t, RAX, rn, 1, true);
    if (!opc) { ldx(t, RDX, rt, 1, false); x_xchg_mr(&t->b, bytes, xm(RAX, off), RDX); return true; }
    if (opc == 1) x_mov_ld(&t->b, bytes, RDX, xm(RAX, off));
    else x_movs_ld(&t->b, bytes, opc == 2, RDX, xm(RAX, off));
    stx(t, rt, RDX, false);
    return true;
}

/* Match a64_fpcr/fpsr_{read,write}, including shared native MXCSR state'''))
edit('src/translate/jit.c',('    case 0xF:\n','    case 0xF:\n        if ((i & 0xFF000000) == 0x5E000000 && t_sha256(t, i)) { ok = true; break; }\n'))
# --- The signature check of every page of an image, with the SHA instructions (hao/pagesum.inc)
(out/'src/loader/pagesum.inc').write_text((Path(__file__).parent/'pagesum.inc').read_text())
edit('src/loader/libval.c',('static bool pages_valid(const uint8_t *bytes,','#include "pagesum.inc"\nstatic bool pages_valid(const uint8_t *bytes,'),
('    for (uint64_t at = 0, i = 0; at < s->code_limit; at += page, i++) {\n','''    uint64_t right = 0;                                         /* found right the quick way; a wrong page is looked at again below, which reports it */
    if ((s->hash_type == CS_HASHTYPE_SHA256 || s->hash_type == CS_HASHTYPE_SHA256_TRUNCATED) && page >= 64)
        right = ps_whole(bytes, slots, s->hash_size, page, s->code_limit / page);
    for (uint64_t at = right * page, i = right; at < s->code_limit; at += page, i++) {
'''))
# --- Only the library is wanted here, not the name: dladdr also searched the library's whole symbol table for it (a third of the time an Electron program takes to load).
edit('src/bridge/abi/varsniff.c',('    if (!dladdr((const void *)(uintptr_t)fn, &d) || !d.dli_fbase) return false;','    extern const struct mach_header *dyld_image_header_containing_address(const void *);\n    if (!(d.dli_fbase = (void *)dyld_image_header_containing_address((const void *)(uintptr_t)fn))) return false;'))
edit('src/bridge/abi/bridge.c',('HAO_PERF_KCALL(HAO_PK_DLADDR_HOSTCODE, dladdr((void *)(uintptr_t)pc, &di));','HAO_PERF_KCALL(HAO_PK_DLADDR_HOSTCODE, (di.dli_fbase = (void *)dyld_image_header_containing_address((void *)(uintptr_t)pc)) != NULL);'),
('    if (!dladdr((void *)(uintptr_t)afp, &da) || !da.dli_fbase) return;','    if (!(da.dli_fbase = (void *)dyld_image_header_containing_address((void *)(uintptr_t)afp))) return;'),
('    if (!dladdr((void *)(uintptr_t)fn, &df) || df.dli_fbase != da.dli_fbase) return;','    if ((df.dli_fbase = (void *)dyld_image_header_containing_address((void *)(uintptr_t)fn)) != da.dli_fbase) return;'))
(out/'src/aot/rips.inc').write_text((Path(__file__).parent/'rips.inc').read_text())
edit('src/aot/perf.c',('''#include <unistd.h>
''','''#include <unistd.h>
#include <mach/mach_vm.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "rips.inc"
'''))
# --- Finding a prepared block. The list of block numbers sorted by guest address needed 23 steps for Electron's 9 million blocks, each in another page of two tables of 37 and 74 MB: most of the
# time a program's start spends in hao. Now the guest address stands in the list itself, and a table says where each 4 KB of the program begins in it: about 8 steps, in one page.
edit('include/hao/aot.h',('/* v11: hdr | ents | links | by[nblocks] (block indices by guest_off) | code */','/* v11: hdr | ents | links | by[nblocks] (blocks by guest_off) | pg[(vmsize >> 12) + 2] (by\'s first with guest_off >= n << 12) | 0 | code, on a page | signature */'),
('typedef struct { uint32_t site, target; } hao_aot_link; ','typedef struct { uint32_t guest_off, code_off; } hao_aot_by;\ntypedef struct { uint32_t site, target; } hao_aot_link; '),
('    const uint32_t *by;\n','    const hao_aot_by *by;\n    const uint32_t *pg;\n'))
edit('src/aot/aot_policy.c',('by_sz = (uint64_t)h.nblocks * 4;','by_sz = (uint64_t)h.nblocks * sizeof(hao_aot_by) + ((h.vmsize >> 12) + 2) * 4;'),
('const uint32_t *by = (const uint32_t *)(const void *)(payload + ents_sz + links_sz);','const hao_aot_by *by = (const hao_aot_by *)(const void *)(payload + ents_sz + links_sz);\n    const uint32_t *pg = (const uint32_t *)(const void *)(by + h.nblocks);'),
('        if (by[k] >= h.nblocks || (k && ents[by[k]].guest_off <= ents[by[k - 1]].guest_off)) REJ("block index %u out of order", k);\n    }\n','''        if (k && by[k].guest_off <= by[k - 1].guest_off) REJ("block index %u out of order", k);
        uint32_t lo = 0, hi = h.nblocks;                        /* the block that starts there */
        while (lo < hi) { uint32_t m = lo + (hi - lo) / 2; if (ents[m].code_off < by[k].code_off) lo = m + 1; else hi = m; }
        if (lo == h.nblocks || ents[lo].code_off != by[k].code_off || ents[lo].guest_off != by[k].guest_off) REJ("block index %u names no block", k);
    }
    for (uint64_t p = 0, k = 0; p < (h.vmsize >> 12) + 2 && !x->sealed; p++) {
        while (k < h.nblocks && by[k].guest_off < p << 12) k++;
        if (pg[p] != k) REJ("page index %llu wrong", (unsigned long long)p);
    }
'''),('v->by = by;','v->by = by; v->pg = pg;'))
edit('src/translate/jit.c',('    const uint32_t *by_guest;  /* block indices by guest_off */\n',''),
('    const uint32_t *by = v->by;   /* in the file, which stays mapped */\n',''),
('v->hdr->nlinks, by, false, filled};','v->hdr->nlinks, false, filled};'),
('''lo = 0, hi = z->nb;
    while (lo < hi) {
        uint32_t m = lo + (hi - lo) / 2;
        if (z->v.ents[z->by_guest[m]].guest_off < go) lo = m + 1; else hi = m;
    }
    if (lo == z->nb || z->v.ents[z->by_guest[lo]].guest_off != go) return NULL;
    uint32_t i = z->by_guest[lo];
''','''lo, hi;
    if (go >= z->v.hdr->vmsize) return NULL;
    lo = z->v.pg[go >> 12]; hi = z->v.pg[(go >> 12) + 1];
    if (hi > z->nb) return NULL;
    while (lo < hi) {
        uint32_t m = lo + (hi - lo) / 2;
        if (z->v.by[m].guest_off < go) lo = m + 1; else hi = m;
    }
    if (lo == z->nb || z->v.by[lo].guest_off != go) return NULL;
    const uint32_t co = z->v.by[lo].code_off;
    if (co >= z->cs) return NULL;
    if (z->direct) {
        if (!insert(pc, z->dst + co)) { cache_exhausted(); return NULL; }
        return z->dst + co;
    }
    uint32_t i = 0;
    for (hi = z->nb; i < hi;) { uint32_t m = i + (hi - i) / 2; if (z->v.ents[m].code_off < co) i = m + 1; else hi = m; }
    if (i == z->nb) return NULL;
'''),
('    const size_t pad = -(sizeof h + nents * (sizeof *ents + 4) + nl * sizeof *links) & 4095;\n    h.file_size = sizeof h + nents * (sizeof *ents + 4) + nl * sizeof *links + pad + h.code_size;',
'''    const size_t npg = (size_t)(h.vmsize >> 12) + 2, tables = nents * (sizeof *ents + sizeof(hao_aot_by)) + nl * sizeof *links + npg * 4;
    const size_t pad = -(sizeof h + tables) & 4095;
    h.file_size = sizeof h + tables + pad + h.code_size;'''),
('    for (size_t e = 0; e < nents; e++, q += 4) { uint32_t i = (uint32_t)sorted[e]; memcpy(q, &i, 4); }\n','''    uint32_t *pg = (uint32_t *)(void *)(q + nents * sizeof(hao_aot_by));
    size_t p = 0;
    for (size_t e = 0; e < nents; e++, q += sizeof(hao_aot_by)) {
        const uint32_t i = (uint32_t)sorted[e];
        const hao_aot_by b = {ents[i].guest_off, ents[i].code_off};
        for (; p < npg && (uint64_t)p << 12 <= b.guest_off; p++) pg[p] = (uint32_t)e;
        memcpy(q, &b, sizeof b);
    }
    for (; p < npg; p++) pg[p] = (uint32_t)nents;
    q += npg * 4;
'''),
# --- Generated code was translated one block at a time, each with a write mapping of its own (made, touched for the first time, removed: 15 of the 20 us). Now what the block leads to is done
# with it, as in image code, as long as it is in the same 4 KB: that is readable, and the program's own notice of a change (IC IVAU) drops every block of it that was noted.
('    if (t->gen) {           /* nothing may be chained to code that can be written over */\n','''    if (t->gen) {           /* nothing may be chained to code that can be written over */
        if (t->links && !t->dry && t->nlinks < t->caplinks) {   /* only so that the burst knows where it leads: an odd site is never written to */
            t->links[t->nlinks].site = 1;
            t->links[t->nlinks++].target = target;
        }
'''),
('typedef struct { uint64_t pc; uint8_t *code; } burst_blk;','typedef struct { uint64_t pc; uint8_t *code; } burst_blk;\nstatic uint64_t burst_after;   /* jit_lock: where the block returns to when it ends in a call */'),
('    int n = fetch_block(p, im, insns);\n    tctx t;\n    memset(&t, 0, sizeof t);\n    t.cpu = jit_cpu;\n    if (im) {','''    int n = fetch_block(p, im, insns);
    burst_after = n && ((insns[n - 1] & 0xFC000000) == 0x94000000 || (insns[n - 1] & 0xFEFFF000) == 0xD63F0000) ? p + 4u * (unsigned)n : 0;
    tctx t;
    memset(&t, 0, sizeof t);
    t.cpu = jit_cpu;
    if (im) {'''),
('burst_find(made_blk, made, p) || !im || hao_image_for_code(p) != im || im->aot ||','burst_find(made_blk, made, p) || (im ? hao_image_for_code(p) != im || im->aot : !gen || p >> 12 != pc >> 12) ||'),
('    unsigned nexit = 0, qn = 0, qi = 0, made = 0;\n','    unsigned nexit = 0, qn = 0, qi = 0, made = 0;\n    const bool gen = !im && hao_guest_gen(pc);\n'),
('            if (qn < BURST * BURST_LINKS + 1) queue[qn++] = links[k].target;\n        }\n','            if (qn < BURST * BURST_LINKS + 1) queue[qn++] = links[k].target;\n        }\n        if (gen && burst_after && qn < BURST * BURST_LINKS + 1) queue[qn++] = burst_after;\n'))
edit('src/translate/jit.c',('    if (code && fd >= 0) {\n','''    if (code && fd >= 0) {
        struct radvisory ra = {(off_t)((const uint8_t *)v->by - file), (int)(v->code - (const uint8_t *)v->by)};
        (void)fcntl(fd, F_RDADVISE, &ra);                       /* the list blocks are found in: read ahead, not page by page */
'''))
# --- The translation table's hash. x ^ x >> 10 ^ x >> 20 keeps neighbours next to each other; densely packed generated code and several such areas over each other made rows of thousands of
# taken slots, and each look-up walked them (measured on a model: 67-126 steps on average, 2.2 now). Groups of eight instructions stay together (one or two cache lines), the groups are scattered.
edit('src/translate/jit.c',('    return (uint32_t)(x ^ (x >> 10) ^ (x >> 20)) & mask;','    return (uint32_t)((((x >> 3) * 0x9E3779B97F4A7C15ull) >> 29) ^ x) & mask;'),
('/* The home slot, as exit_indirect\'s inline probe computes it: x ^ x >> 10 ^\n * x >> 20 of x = pc >> 2, so code aligned to pages (functions spread over\n * many images) still spreads over a small table. */','/* The home slot, as the probe stub computes it too, of x = pc >> 2 */'),
('''    x_shift_ri(&b, XSHR, 1, R10, 10);
    x_alu_rr(&b, XXOR, 1, R9, R10);
    x_shift_ri(&b, XSHR, 1, R10, 10);
    x_alu_rr(&b, XXOR, 1, R9, R10);                              /* x ^ x >> 10 ^ x >> 20 */
''','''    x_shift_ri(&b, XSHR, 1, R10, 3);
    x_mov_ri(&b, R11, 0x9E3779B97F4A7C15ull);
    x_imul_rr(&b, 1, R10, R11);
    x_shift_ri(&b, XSHR, 1, R10, 29);
    x_alu_rr(&b, XXOR, 1, R9, R10);                              /* (x >> 3) * K >> 29 ^ x */
'''))
# --- The jump cache: 2048 blocks per thread were far too few for a large JavaScript program (a third of Antigravity's start was spent in what a miss there costs).
edit('include/hao/runtime.h',('#define HAO_JIT_JC_SLOTS 2048 ','#ifndef HAO_JC\n#define HAO_JC 16384\n#endif\n#define HAO_JIT_JC_SLOTS HAO_JC '))
# The measuring build also counts what the probe stub does (HAO_COUNT_DX=1).
edit('src/translate/jit.c',('    size_t probe_at = xb_len(&b);\n','''#ifdef HAO_PERF_BUILD
    jit_count_dispatch = getenv("HAO_COUNT_DX") != NULL;
#endif
    size_t probe_at = xb_len(&b);
'''),('    if (b.overflow || b.bad) abort();\n    static uint8_t eh_probe[96]','''#ifdef HAO_PERF_BUILD
    jit_count_dispatch = false;
#endif
    if (b.overflow || b.bad) abort();
    static uint8_t eh_probe[96]'''),
('static void dx_count(xbuf *b, int k) { dx_count_r(b, k, RCX); }','''static void dx_count(xbuf *b, int k) { dx_count_r(b, k, RCX); }
#ifdef HAO_PERF_BUILD
void hao_perf_dx(FILE *f)
{
    fprintf(f, "hao-perf: stub: probes %llu (found %llu, not found %llu, second table %llu), native calls %llu; import calls %llu (guest %llu, native %llu, back %llu)\\n", st_dx[DX_PROBE], st_dx[DX_PROBE_HIT],
            st_dx[DX_PROBE_MISS], st_dx[DX_VICTIM_HIT], st_dx[DX_NATIVE_MADE], st_dx[DX_FUSED], st_dx[DX_FUSED_HIT], st_dx[DX_FUSED_MADE], st_dx[DX_FUSED_BACK]);
}
#endif'''))
edit('src/aot/perf.c',('    hao_perf_traps(f);\n','    hao_perf_traps(f);\n    extern void hao_perf_dx(FILE *);\n    hao_perf_dx(f);\n'))
edit('src/translate/jit.c',('    dx_count_r(&b, DX_PROBE_HIT, R8);\n','''    dx_count_r(&b, DX_PROBE_HIT, R8);
#ifdef HAO_PERF_BUILD
    if (jit_count_dispatch) {                                   /* the last million targets found in the table */
        x_mov_ri(&b, R8, (uint64_t)(uintptr_t)&dx_ring_n);
        x_mov_ld(&b, 8, R9, xm(R8, 0));
        x_alu_mi(&b, XADD, 1, xm(R8, 0), 1);
        x_alu_ri(&b, XAND, 1, R9, DX_RING - 1);
        x_mov_ri(&b, R10, (uint64_t)(uintptr_t)dx_ring);
        x_shift_ri(&b, XSHL, 1, R9, 1);
        x_mov_st(&b, 8, xmi(R10, R9, 8, 0), RAX);
        x_mov_st(&b, 8, xmi(R10, R9, 8, 8), RBX);
    }
#endif
'''),('#ifdef HAO_PERF_BUILD\nvoid hao_perf_dx(FILE *f)\n{\n','''#ifdef HAO_PERF_BUILD
#define DX_RING (1 << 21)
static uint64_t dx_ring[2 * DX_RING], dx_ring_n;
void hao_perf_dx(FILE *f)
{
    if (getenv("HAO_RIPS")) {
        char name[1024];
        snprintf(name, sizeof name, "%s/%d.ring", getenv("HAO_RIPS"), getpid());
        FILE *o = fopen(name, "w");
        if (o) { fwrite(dx_ring, 16, dx_ring_n < DX_RING ? dx_ring_n : DX_RING, o); fclose(o); }
    }
'''))
# --- The jump cache's index. V8 keeps a second copy of its built-in functions, at an address with the same low 16 bits: each function and its copy fought for one slot (2.8 million misses in the
# first five seconds of Antigravity, at any size of the cache). Mixing in the bits above leaves a quarter.
def edit_all(name,n,old,new):
    t=done.get(name) or (src/name).read_text()
    if t.count(old)!=n:raise SystemExit(f'{name}: {t.count(old)} times, not {n}: {old[:70]!r}')
    done[name]=t=t.replace(old,new);(out/name).write_text(t)
edit_all('src/translate/jit.c',3,'    x_mov_rr(&b, 0, RDX, RAX);\n    x_alu_ri(&b, XAND, 0, RDX, (int32_t)((HAO_JIT_JC_SLOTS - 1) << 2));\n','    jc_index(&b);\n')
edit('src/translate/jit.c',('    x_mov_rr(&t->b, 0, RDX, RAX);\n    x_alu_ri(&t->b, XAND, 0, RDX, (int32_t)((HAO_JIT_JC_SLOTS - 1) << 2));\n','    jc_index(&t->b);\n'),
('static void exit_indirect(tctx *t, int kind)\n{\n','''/* edx = four times the jump cache slot of the target in rax: (pc ^ pc >> 14) >> 2, within the low 32 bits (jc_slot) */
static void jc_index(xbuf *b)
{
    x_mov_rr(b, 0, RDX, RAX);
    x_shift_ri(b, XSHR, 0, RDX, 14);
    x_alu_rr(b, XXOR, 0, RDX, RAX);
    x_alu_ri(b, XAND, 0, RDX, (int32_t)((HAO_JIT_JC_SLOTS - 1) << 2));
}
static inline uint32_t jc_slot(uint64_t pc) { return (((uint32_t)pc ^ (uint32_t)pc >> 14) >> 2) & (HAO_JIT_JC_SLOTS - 1); }
static void exit_indirect(tctx *t, int kind)
{
'''),
('&th->jit_jc[(c->pc >> 2) & (HAO_JIT_JC_SLOTS - 1)];','&th->jit_jc[jc_slot(c->pc)];'),
('rdx = (pc & (SLOTS - 1) << 2), twice the slot\'s offset / 4: the','rdx = four times the slot (jc_index): the'))
# the misses' records (16 bytes each) need not grow with the cache: 2048 of them
edit('include/hao/runtime.h',('#define HAO_JIT_JC_WORDS (3 * HAO_JIT_JC_SLOTS + HAO_JIT_JC_VICTIMS)','#define HAO_JIT_JC_MISSES 2048  /* two words each */\n#define HAO_JIT_JC_VICTIM0 (HAO_JIT_JC_SLOTS + 2 * HAO_JIT_JC_MISSES)\n#define HAO_JIT_JC_WORDS (HAO_JIT_JC_VICTIM0 + HAO_JIT_JC_VICTIMS)'))
edit_all('src/translate/jit.c',2,'24 * HAO_JIT_JC_SLOTS','8 * HAO_JIT_JC_VICTIM0')
edit_all('src/translate/jit.c',2,'jc[3 * HAO_JIT_JC_SLOTS + ','jc[HAO_JIT_JC_VICTIM0 + ')
edit('src/translate/jit.c',('    x_lea(&b, 1, RDI, xmi(RCX, RDX, 4, 8 * HAO_JIT_JC_SLOTS)); ','    x_mov_rr(&b, 0, RDI, RDX);\n    x_alu_ri(&b, XAND, 0, RDI, (HAO_JIT_JC_MISSES - 1) << 2);\n    x_lea(&b, 1, RDI, xmi(RCX, RDI, 4, 8 * HAO_JIT_JC_SLOTS)); '))
# --- Preparing files: one block that cannot be written (data between functions read as code, with an address far outside the file) no longer costs the whole file, as in the ffmpeg library
# of every Electron app. The block is left out; should a program really run it, it is translated then, like any other block a file lacks.
edit('src/translate/jit.c',('        nents++;\n        emit_block(&t, pc, insns, n);\n        if (!t.links) goto oom;\n','''        nents++;
        const int links_before = t.nlinks;
        emit_block(&t, pc, insns, n);
        if (!t.links) goto oom;
        if (!mapped && !t.b.overflow && (t.not_pic || t.b.bad)) {
            t.b.p = buf + ents[--nents].code_off;
            t.nlinks = links_before;
            t.not_pic = t.b.bad = false;
            left_out++;
            continue;
        }
'''),
('    uint64_t ninsns = 0;\n    const size_t most =','    uint64_t ninsns = 0;\n    size_t left_out = 0;\n    const size_t most ='),
('    /* the literal table after the blocks, located by code[8..15] (aot.h) */\n','    if (left_out && verbose) fprintf(stderr, "hao-aot: %s: %zu blocks left out: they name addresses far outside the file\\n", im->path, left_out);\n    /* the literal table after the blocks, located by code[8..15] (aot.h) */\n'),
# --- Programs whose LC_UUID is all zeros (Go writes that) shared one file name, so each start made the last one's file again. They go by their code's identity.
('typedef struct { uint32_t kind, hash; uint8_t id[HAO_AOT_ID_LEN]; } aot_id;\n',''),
('static void aot_name(hao_image *im, char *out, size_t n, const char *ext)\n{\n    char u[33];\n    for (int k = 0; k < 16; k++) snprintf(u + 2 * k, 3, "%02x", im->uuid[k]);\n','''typedef struct { uint32_t kind, hash; uint8_t id[HAO_AOT_ID_LEN]; } aot_id;
static bool aot_image_id(const hao_image *im, aot_id *out, char *why, size_t n);
static void aot_name(hao_image *im, char *out, size_t n, const char *ext)
{
    static const uint8_t none[16];
    char u[33], w[512];
    const uint8_t *by = im->uuid;
    aot_id id;
    if (!memcmp(by, none, sizeof none) && aot_image_id(im, &id, w, sizeof w)) by = id.id;
    for (int k = 0; k < 16; k++) snprintf(u + 2 * k, 3, "%02x", by[k]);
'''))
# The measuring build writes down each instruction that is left to the interpreter (HAO_SLOW=FILE, four bytes each).
edit('src/translate/jit.c',('        if (translate_insn(t, insns[k], pc + 4u * (unsigned)k)) break;\n','''#ifdef HAO_PERF_BUILD
        static FILE *slow; static bool slow_asked;
        if (!slow_asked) { slow_asked = true; const char *f = getenv("HAO_SLOW"); if (f) slow = fopen(f, "a"); }
        uint64_t slow_was = st_helper;
        bool slow_end = translate_insn(t, insns[k], pc + 4u * (unsigned)k);
        if (slow && !t->dry && st_helper > slow_was) fwrite(&insns[k], 4, 1, slow);
        if (slow_end) break;
#else
        if (translate_insn(t, insns[k], pc + 4u * (unsigned)k)) break;
#endif
'''))
# --- lanes.inc: instructions of picture, video, 3D and checksum code that went to the interpreter one at a time.
(out/'src/translate/lanes.inc').write_text((Path(__file__).with_name('lanes.inc')).read_text())
edit('src/translate/jit.c',('/* The groups in a64_exec_simd\'s order (none of the masks overlap an\n','#include "lanes.inc"\n\n/* The groups in a64_exec_simd\'s order (none of the masks overlap an\n'),
('    if (t_simd_dot(t, i)) return true;\n','    if (t_simd_dot(t, i) || t_lanes(t, i, pc)) return true;\n'),
('        if (BIT(i, 21) || (opc & 1)) return false;               /* LD2-LD4 / ST2-ST4 (and LDnR) */\n','        if (BIT(i, 21) || (opc & 1)) return t_lane_structures(t, i);\n'),
('static bool t_ldst_simd(tctx *t, uint32_t i, uint64_t pc)\n{\n','static bool t_lane_structures(tctx *t, uint32_t i);\nstatic bool t_ldst_simd(tctx *t, uint32_t i, uint64_t pc)\n{\n'),
('        if (op == 8 && !dbl) { t_scalar_indexed_mul(t, i, pc, 0, 0); return true; }\n','        if (op == 8) { t_scalar_indexed_mul(t, i, pc, dbl, 0); return true; }\n'),
('    if ((i & 0xFFE0FC00) == 0x1E208800) {\n        vconst(t, 2, 0x80000000, false);','    if ((i & 0xFFA0FC00) == 0x1E208800) {\n        vconst(t, 2, dbl ? 0x8000000000000000ull : 0x80000000ull, false);'),
('static bool t_fp(tctx *t, uint32_t i, uint64_t pc)\n{\n','static bool t_fixed_scalar(tctx *t, uint32_t i, uint64_t pc);\nstatic bool t_fp(tctx *t, uint32_t i, uint64_t pc)\n{\n    if ((i & 0x7FBE0000) == 0x1E020000) return t_fixed_scalar(t, i, pc);\n'),
('static bool t_dp2(tctx *t, uint32_t i)\n{\n','static bool t_crc32_zip(tctx *t, uint32_t i);\nstatic bool t_dp2(tctx *t, uint32_t i)\n{\n    if ((i & 0x7FE0F000) == 0x1AC04000) return t_crc32_zip(t, i);\n'),
# FACGE, FACGT: the comparison of the absolute values
('    case 0x44: o = VFP_GE; break;\n    case 0x64: o = VFP_GT; break;\n','    case 0x44: case 0x45: o = VFP_GE; break;\n    case 0x64: case 0x65: o = VFP_GT; break;\n'),
('        case 0x04: case 0x44: case 0x64:\n','        case 0x04: case 0x44: case 0x64: case 0x45: case 0x65:\n'),
('            /* cmpeqps x, y; cmpleps y, x (x >= y); cmpltps y, x (x > y) */\n','            if ((insn & 0xBF20FC00) == 0x2E20EC00) { P(0xDB, 0, 6); P(0xDB, 1, 6); }\n            /* cmpeqps x, y; cmpleps y, x (x >= y); cmpltps y, x (x > y) */\n'),
('    P(0x6F, 2, op == VFP_EQ ? 0 : 1);\n    x_sse_rri(&t->b, 0x66, 0xC2, 2, op == VFP_EQ ? 1 : 0,\n','    if ((i & 0xBF20FC00) == 0x2E20EC00) { P(0xDB, 0, 10); P(0xDB, 1, 10); }\n    P(0x6F, 2, op == VFP_EQ ? 0 : 1);\n    x_sse_rri(&t->b, 0x66, 0xC2, 2, op == VFP_EQ ? 1 : 0,\n'))
# --- Starting a program (about 1000 small ARM programs belong to macOS itself; each start cost 15 ms more than an Intel one).
# The identity list is asked for one row, not made into a sorted table of all of them in every process.
(out/'src/loader/idlist.c').write_text((Path(__file__).with_name('idlist.c')).read_text())
# The system's own folder of finished translations: once found safe (every folder above it is root's and nobody else may write), only root could change that: not looked at again for each library.
edit('src/translate/jit.c',('''    why[0] = 0;
    if (!realpath(d->path, canon)) return -1;
    if (!hao_aot_literal_ok(d->path, why, n)) return -1;
''','''    why[0] = 0;
    static char *safe[4];                                         /* the folder's path, then its real one */
    const bool system_kind = d->kind == HAO_AOT_SYS || d->kind == HAO_AOT_SYS_RO;
    const char *known = NULL;
    for (int k = 0; system_kind && k < 4; k++) {
        const char *s = __atomic_load_n(&safe[k], __ATOMIC_ACQUIRE);
        if (s && !strcmp(s, d->path)) known = s + strlen(s) + 1;
    }
    if (known) snprintf(canon, sizeof canon, "%s", known);
    else {
        if (!realpath(d->path, canon)) return -1;
        if (!hao_aot_literal_ok(d->path, why, n)) return -1;
    }
'''),('    if (!hao_aot_dir_ok(canon, d->kind, geteuid(), why, n)) return -1;\n','''    if (!known) {
        if (!hao_aot_dir_ok(canon, d->kind, geteuid(), why, n)) return -1;
        size_t a = strlen(d->path) + 1, b = strlen(canon) + 1;
        char *s = system_kind ? malloc(a + b) : NULL;
        if (s) {
            memcpy(s, d->path, a);
            memcpy(s + a, canon, b);
            int k = 0;
            for (char *none = NULL; k < 4 && !__atomic_compare_exchange_n(&safe[k], &none, s, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); k++) none = NULL;
            if (k == 4) free(s);
        }
    }
'''))
# The user's own list of programs that see the real processor: its folder comes from HOME when that is this user's, and only a list that is there costs the question to opendirectoryd.
edit('src/translate/hostcpu.c',('        struct passwd *pw = got != LIST_NONE ||','''        const char *home = getenv("HOME");
        struct stat own;
        if (got == LIST_NONE && home && home[0] == '/' && hao_env_tier() != HAO_ENV_SETUGID) {
            const char *box = strstr(home, "/Library/Containers/");   /* a program in a sandbox has a HOME of its own */
            int len = (int)(box ? (size_t)(box - home) : strlen(home));
            if (len < 1000) {
                snprintf(p, sizeof p, "%.*s", len, home);
                if (lstat(p, &own) == 0 && S_ISDIR(own.st_mode) && own.st_uid == getuid()) {
                    snprintf(p, sizeof p, "%.*s/" NATIVE_CPU_REL, len, home);
                    if (access(p, F_OK) != 0 && errno == ENOENT) return;
                }
            }
        }
        struct passwd *pw = got != LIST_NONE ||'''))
# The user's own folder of translations (~/Library/Caches/hao) is found through opendirectoryd, a question to another process at each start. When HOME is this user's folder and holds none, there is
# nothing to ask for: HOME can only take that folder away, never name another one.
edit('src/translate/jit.c',('    const char *pw = tier == HAO_ENV_OPEN ? aot_pw_dir(eu, home, sizeof home) : NULL;\n','    const char *pw = tier == HAO_ENV_OPEN && !hao_aot_system_only && !aot_no_user_folder(eu) ? aot_pw_dir(eu, home, sizeof home) : NULL;\n'),
('static int aot_dirs(hao_aot_dir *d, int *w, char *why, size_t n)\n{\n','''static bool aot_no_user_folder(uid_t eu)
{
    static int known;                                            /* 1: there is none */
    if (__atomic_load_n(&known, __ATOMIC_ACQUIRE)) return true;
    const char *h = getenv("HOME");
    char p[1100];
    struct stat st;
    if (!h || h[0] != '/' || strstr(h, "/Library/Containers/") || strlen(h) > 1000 || lstat(h, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != eu) return false;
    snprintf(p, sizeof p, "%s/Library/Caches/hao", h);
    if (lstat(p, &st) == 0 || errno != ENOENT) return false;
    __atomic_store_n(&known, 1, __ATOMIC_RELEASE);
    return true;
}

static int aot_dirs(hao_aot_dir *d, int *w, char *why, size_t n)
{
'''))
# --- hao/patches: changes proposed by a review (Google's Antigravity, 26 December 2026), looked through and tested here. A hunk must match exactly, once.
def patch(file):
    import re
    text=(Path(__file__).with_name('patches')/file).read_text()
    for part in re.split(r'(?m)^--- a/.*\n',text)[1:]:
        name=re.match(r'\+\+\+ b/(\S+)',part)[1]
        for h in re.split(r'(?m)^@@.*@@.*\n',part)[1:]:
            lines=[l if l else ' ' for l in h.rstrip('\n').split('\n')]
            edit(name,('\n'.join(l[1:] for l in lines if l[0]!='+')+'\n','\n'.join(l[1:] for l in lines if l[0]!='-')+'\n'))
for f in ('names-once.diff','function-slots.diff','sealed-units.diff','page-at-once.diff'):patch(f)
# A second review (OpenAI's Codex, 26 December 2026): shorter code for branches, comparisons, CSET and indexed memory, one instruction for atomics without a result, generated code's direct branches,
# cheaper callbacks and bridge calls. The faults it found are mended below.
patch('shorter-code.diff')
# a jump to address 0 matched the table's empty entry
edit('src/translate/jit.c',('        if (p == pc) return e;\n        if (!p) return NULL;\n','        if (!p) return NULL;\n        if (p == pc) return e;\n'),
('''    x_alu_rm(&b, XCMP, 1, RAX, xm(R11, 0));
    size_t hit = x_jcc8(&b, XCC_E);
    x_alu_mi(&b, XCMP, 1, xm(R11, 0), 0);
    size_t miss = x_jcc8(&b, XCC_E);
''','''    x_alu_mi(&b, XCMP, 1, xm(R11, 0), 0);
    size_t miss = x_jcc8(&b, XCC_E);
    x_alu_rm(&b, XCMP, 1, RAX, xm(R11, 0));
    size_t hit = x_jcc8(&b, XCC_E);
'''),
('(uint64_t)(sext(BITS(a, 23, 5) << 2 | BITS(a, 30, 29), 21) << 12)','((uint64_t)sext(BITS(a, 23, 5) << 2 | BITS(a, 30, 29), 21) << 12)'),
# the scratch state of a leaf belongs to it until its results are copied
('    __atomic_store_n(&th->leaf_busy, 0, __ATOMIC_RELAXED);\n    return s;\n','    return s;                                     /* the caller copies the results, then clears leaf_busy */\n'))
edit('src/loader/runtime.c',('''    uint64_t x[4] = {s->x[0], s->x[1], s->x[2], s->x[3]};
    hao_swift_objects_leaf_result(t, f->target, x);
    for (int k = 0; k < 4; k++) { f->gpr[k] = x[k]; memcpy(f->xmm[k], &s->v[k], 16); }
''','''    uint64_t x[4] = {s->x[0], s->x[1], s->x[2], s->x[3]};
    for (int k = 0; k < 4; k++) memcpy(f->xmm[k], &s->v[k], 16);
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    __atomic_store_n(&t->leaf_busy, 0, __ATOMIC_RELAXED);
    hao_swift_objects_leaf_result(t, f->target, x);
    for (int k = 0; k < 4; k++) f->gpr[k] = x[k];
'''))
# a function that writes its return address is no leaf
edit('src/bridge/swift/leaf.c',('            int r = step(i, p.pc, &p.gdef, &p.vdef, &t);\n','            int r = step(i, p.pc, &p.gdef, &p.vdef, &t);\n            if (p.gdef >> 30 & 1) r = 0;\n'))
edit('src/bridge/abi/interpose.c',('#define XS_MAX 2048\n','#define XS_MAX 32768\n'))
edit('src/bridge/abi/bridge.c',('    hao_plan_table *t = hao_plan_tab;\n    if (!t) return NULL;\n    hao_plan_slot *s = tab_slot(t, a);\n    if (s->key == a) {','    hao_plan_table *t = hao_plan_tab;\n    if (!t || !a) return NULL;                       /* 0 marks an empty place */\n    hao_plan_slot *s = tab_slot(t, a);\n    if (s->key == a) {'))
edit('src/bridge/swift/leaf.c',('(leaf_path){pc, 0x3fu | 1u << 30, 0}','(leaf_path){pc, 0x3fu, 0}'))
# a jump into the first page is a fault the program can catch, at that address; no table answers for it (0 marks their empty places)
edit('src/loader/runtime.c',('static inline bool ncache_get(hao_thread *t, uint64_t pc, uint64_t *target, uint64_t *x1, const hao_plan **plan)\n{\n','static inline bool ncache_get(hao_thread *t, uint64_t pc, uint64_t *target, uint64_t *x1, const hao_plan **plan)\n{\n    if (pc < 4096) return false;\n'),
('        } else if (hao_is_trap(pc) || (!hao_image_for_code(pc) && !hao_guest_gen(pc))) {\n','        } else if (pc >= 4096 && (hao_is_trap(pc) || (!hao_image_for_code(pc) && !hao_guest_gen(pc)))) {\n'),
('        int st;\n        if (hao_use_jit) {\n            st = hao_jit_run_block(t);','        int st;\n        if (hao_use_jit && pc >= 4096) {\n            st = hao_jit_run_block(t);'))
# --- A program file that somebody could change is no longer read into memory of its own (200 MB for each process of an Electron app). The kernel's copy of the mapping (mach_vm_copy) keeps the bytes as they are
# now: whoever writes to the file later, the kernel first gives our view its own copy of the page (UPL_WILL_MODIFY; build/slow/snap.c: write, uncached write, shared map, sync, replacing). What is checked is still what runs.
edit('src/loader/macho.c',('''        /* read once; what is read is what is checked and what runs */
        uint8_t *m = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (m == MAP_FAILED) SERR(''','''        /* read once; what is read is what is checked and what runs */
        struct statfs fs;
        void *view = MAP_FAILED;
        mach_vm_address_t kept = 0;
        if (!hao_slice_test_path && sl->size >= 1u << 20 && fstatfs(fd, &fs) == 0 && (fs.f_flags & MNT_LOCAL) && !strcmp(fs.f_fstypename, "apfs"))
            view = mmap(NULL, len, PROT_READ, MAP_PRIVATE, fd, (off_t)sl->off);
        if (view != MAP_FAILED) {
            bool ok = mach_vm_allocate(mach_task_self(), &kept, len, VM_FLAGS_ANYWHERE) == KERN_SUCCESS;
            if (ok && (mach_vm_copy(mach_task_self(), (mach_vm_address_t)(uintptr_t)view, len, kept) != KERN_SUCCESS || mprotect((void *)(uintptr_t)kept, len, PROT_READ) != 0)) {
                mach_vm_deallocate(mach_task_self(), kept, len);
                ok = false;
            }
            munmap(view, len);
            struct stat now;                                    /* shorter now: its end would be a fault, not bytes */
            if (ok && (fstat(fd, &now) != 0 || now.st_size != st.st_size)) { mach_vm_deallocate(mach_task_self(), kept, len); SERR("the file changed while it was opened"); }
            if (ok) {
                madvise((void *)(uintptr_t)kept, len, MADV_WILLNEED);   /* all of it is hashed next: half the cost of its page faults (build/slow/src/pre.c) */
                sl->bytes = (const uint8_t *)(uintptr_t)kept;
                sl->copied = true;
                if (!parse_main_slice(sl, true, fat_sub, why, n)) goto fail;
                return sl;
            }
        }
        uint8_t *m = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (m == MAP_FAILED) SERR('''))
# --- Plain pointers (rebases) of chained fixups are written in place while the chain is walked. Before, each of a million got a 24-byte record first, and a second pass applied them. Imports still wait for their addresses.
# The image is not finished yet, and one that turns out to be malformed is thrown away as before. The first touch of a page is a write, so that it costs one page fault instead of two.
edit('src/loader/macho.c',('''static int plan_chained(hao_image *img, const uint8_t *lc_data, uint32_t lc_size, fixup_plan *plan,
''','''/* the pointer at LOC is VALUE: a function's exact start is a candidate for a native entry point */
static inline void fnslot_seen(hao_image *img, uint64_t loc, uint64_t value)
{
    if (!img->nfstarts || value < img->fstarts[0] || value > img->fstarts[img->nfstarts - 1] || (value & 3)) return;
    size_t lo = 0, hi = img->nfstarts;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (img->fstarts[mid] < value) lo = mid + 1; else hi = mid;
    }
    if (lo < img->nfstarts && img->fstarts[lo] == value) note_fnslot(img, loc);
}

static int plan_chained(hao_image *img, const uint8_t *lc_data, uint32_t lc_size, fixup_plan *plan,
'''),('''                uint64_t loc = seg_lo + off;
                uint64_t raw;
                memcpy(&raw, (void *)(uintptr_t)loc, 8);
''','''                uint64_t loc = seg_lo + off;
                uint64_t raw;
                if (loc >> 12 != touched) {
                    touched = loc >> 12;
                    __asm__ volatile("lock; orb $0, %0" : "+m"(*(uint8_t *)(uintptr_t)loc) : : "cc");
                }
                memcpy(&raw, (void *)(uintptr_t)loc, 8);
'''),('''        uint64_t seg_lo = sg->vmaddr + img->slide, seg_len = sg->vmsize;
        for (uint32_t pg = 0;''','''        uint64_t seg_lo = sg->vmaddr + img->slide, seg_len = sg->vmsize, touched = 0;
        for (uint32_t pg = 0;'''),('''                if (!plan_write(plan, loc, val, index)) CERR("out of memory for fixup records");
''','''                if (index == SIZE_MAX && (!next || next * (uint64_t)stride >= 8)) {      /* the next link does not lie in these 8 bytes */
                    memcpy((void *)(uintptr_t)loc, &val, 8);
                    img->n_rebase++;
                    fnslot_seen(img, loc, val);
                } else if (!plan_write(plan, loc, val, index)) CERR("out of memory for fixup records");
'''))
# --- Code a program writes while it runs (JavaScript): its direct branches are joined too, as those of a program's own code. The idea and the first version came from a third review (Google's Antigravity,
# 26 December 2026); it joined later as well and took every join back one by one, which cost 60 us each. Here blocks are joined only while they are written, and every such block starts with "test eax, N"
# (A9 N): no effect, the flags are in memory there. N is the way to the block's last piece, which leaves for the dispatcher. When the program writes over the code, that one byte becomes E9, "jmp N":
# whoever is joined to the block, one write takes them all back. Other branches use the thread's jump cache as before.
edit('src/translate/jit.c',
('typedef struct { uint64_t page; uint64_t start[16]; } gen_page;','typedef struct { uint64_t page; uint64_t start[16], joined[16]; } gen_page;   /* a block starts here; other code jumps straight to it */'),
("""static void gen_drop(uint64_t pc)
{
    for (jtab *t = table; t; t = t->prev) {
        tentry *e = jtab_find(t, pc);
        if (e->pc == pc) __atomic_store_n(&e->code, stale_stub, __ATOMIC_RELEASE);
    }
    st_gen_stale++;
}
""","""static uint8_t *gen_drop(uint64_t pc)                       /* the block's code, or NULL */
{
    uint8_t *was = NULL;
    for (jtab *t = table; t; t = t->prev) {
        tentry *e = jtab_find(t, pc);
        if (e->pc != pc) continue;
        void *code = __atomic_exchange_n(&e->code, stale_stub, __ATOMIC_ACQ_REL);
        if (code != stale_stub) was = code;
    }
    st_gen_stale++;
    return was;
}
/* jit_lock held: the instruction these blocks begin with is switched from "test eax, N" to "jmp N" (emit_block). One write mapping for those that lie close together. */
enum { GEN_SHUT = 512, GEN_NEAR = 256 << 10 };
static void gen_shut(uint8_t **code, unsigned n)
{
    for (unsigned gap = n / 2; gap; gap /= 2)
        for (unsigned i = gap; i < n; i++)
            for (unsigned j = i; j >= gap && code[j - gap] > code[j]; j -= gap) { uint8_t *x = code[j]; code[j] = code[j - gap]; code[j - gap] = x; }
    for (unsigned i = 0, k; i < n; i = k) {
        for (k = i + 1; k < n && code[k] - code[i] < GEN_NEAR && wx_together(code[i], code[k]); k++) { }
        hao_wx_win win;
        size_t len = (size_t)(code[k - 1] - code[i]) + 1;
        uint8_t *w = hao_wx_begin(code[i], len, &win);
        if (!w) return;                                         /* frozen: nothing translated runs any more */
        for (unsigned j = i; j < k; j++) {
            uint8_t *at = w + (code[j] - code[i]);
            if (*at == 0xA9) __atomic_store_n(at, 0xE9, __ATOMIC_RELEASE);
        }
        hao_wx_end(&win, len);
    }
}
"""),
("""    bool all = pages > gen_mask;                            /* a large range: go through the pages that have code instead */
""","""    bool all = pages > gen_mask;                            /* a large range: go through the pages that have code instead */
    static uint8_t *shut[GEN_SHUT];                         /* jit_lock */
    unsigned nshut = 0;
"""),
("""                g->start[w] &= ~(1ull << bit);
                gen_drop(pc);
            }
    }
    pthread_mutex_unlock(&jit_lock);
""","""                g->start[w] &= ~(1ull << bit);
                uint8_t *code = gen_drop(pc);
                if (!(g->joined[w] >> bit & 1)) continue;
                g->joined[w] &= ~(1ull << bit);
                if (code) shut[nshut++] = code;
                if (nshut == GEN_SHUT) { gen_shut(shut, nshut); nshut = 0; }
            }
    }
    if (nshut) gen_shut(shut, nshut);
    pthread_mutex_unlock(&jit_lock);
"""),
("static bool gen_note(uint64_t pc)\n","""/* jit_lock held: a branch is about to be joined to the block at pc */
static bool gen_join(uint64_t pc)
{
    gen_page *g = gen_find(pc & ~4095ull, true);
    if (!g) return false;
    g->joined[(pc & 4095) >> 8] |= 1ull << ((pc >> 2) & 63);
    return true;
}
static bool wx_together(const uint8_t *a, const uint8_t *b);
static bool gen_note(uint64_t pc)
"""),
("/* Does [a, a+n) overlap hao's executable memory or the thunks' table","""/* do both lie in one region, so that one write mapping can cover them? */
static bool wx_together(const uint8_t *a, const uint8_t *b)
{
    uint32_t k = __atomic_load_n(&wx_n, __ATOMIC_ACQUIRE);
    for (uint32_t i = 0; i < k; i++)
        if ((uintptr_t)a >= wx_reg[i].x && (uintptr_t)a - wx_reg[i].x < wx_reg[i].size) return (uintptr_t)b >= wx_reg[i].x && (uintptr_t)b - wx_reg[i].x < wx_reg[i].size;
    return false;
}

/* Does [a, a+n) overlap hao's executable memory or the thunks' table"""),
("""    if (t->gen) {           /* nothing may be chained to code that can be written over */
        if (t->links && !t->dry && t->nlinks < t->caplinks) {   /* only so that the burst knows where it leads: an odd site is never written to */
            t->links[t->nlinks].site = 1;
            t->links[t->nlinks++].target = target;
        }
        fl_materialize(t);
        gaddr(t, RAX, target);
""","""    if (t->gen) {           /* joined by translate() when the target is there already; else through the jump cache */
        fl_materialize(t);
        x_nopn(&t->b, (int)((3 - xb_len(&t->b)) & 3));
        size_t j = x_jmp32(&t->b);
        x_patch32(&t->b, j, xb_len(&t->b));
        if (t->links && !t->dry && t->nlinks < t->caplinks) {
            t->links[t->nlinks].site = (uint32_t)j;
            t->links[t->nlinks++].target = target;
        }
        gaddr(t, RAX, target);
"""),
("""    t->nlits = 0;
    int k;
    for (k = 0; k < n; k++) {
        t->idx = k;
""","""    t->nlits = 0;
    int k;
    size_t shut = 0;
    if (t->gen) {           /* "test eax, N"; "jmp N" once the code was written over (gen_shut) */
        shut = x_jmp32(&t->b);
        if (!t->b.count && !t->b.overflow) t->b.start[shut - 1] = 0xA9;
    }
    for (k = 0; k < n; k++) {
        t->idx = k;
"""),
("""    if (t->nlits) closure_pool(t);
    if (t->dry) return;
""","""    if (t->nlits) closure_pool(t);
    if (t->gen) {
        x_patch32(&t->b, shut, xb_len(&t->b));
        gaddr(t, RAX, pc);
        x_mov_st(&t->b, 8, xm(RBX, CPU_OFF_PC), RAX);
        x_mov_mi(&t->b, 8, xm(RBX, CPU_OFF_SCRATCH0), 0);
        exit_with(t, HAO_EXIT_BRANCH);
    }
    if (t->dry) return;
"""),
("    for (unsigned k = 0; !gen && k < nexit && !hao_opt.no_chain; k++) {\n","    for (unsigned k = 0; k < nexit && !hao_opt.no_chain; k++) {\n"),
("        if (!next || (site & 3) || hao_is_trap(exits[k].target) || !hao_image_for_code(exits[k].target) ||\n","        if (!next || (site & 3) || hao_is_trap(exits[k].target) || (gen ? hao_image_for_code(exits[k].target) || !hao_guest_gen(exits[k].target) : !hao_image_for_code(exits[k].target)) ||\n"),
("        int32_t rel = (int32_t)((intptr_t)next - (intptr_t)(site + 4));\n        memcpy(w + (site - (uintptr_t)start), &rel, 4);\n","        if (gen && !gen_join(exits[k].target)) continue;\n        int32_t rel = (int32_t)((intptr_t)next - (intptr_t)(site + 4));\n        memcpy(w + (site - (uintptr_t)start), &rel, 4);\n"),
# cpu.pc no longer names a joined block: a signal in such code finds its place as in a program's own code while the block is the valid one (it is computed from the code as it is now), otherwise the block's start
("""    hao_image *im = hao_image_for_code_peek(pc);
    if (!im) return false;
    uint32_t insns[MAX_BLOCK_INSNS], off[MAX_BLOCK_INSNS + 1];
""","""    hao_image *im = hao_image_for_code_peek(pc);
    if (!im && !hao_guest_gen(pc)) return false;
    if (!im && lookup(pc) != (void *)(uintptr_t)code) { *guest_pc = pc; return false; }
    uint32_t insns[MAX_BLOCK_INSNS], off[MAX_BLOCK_INSNS + 1];
"""),
("""    t.rec_fl = fl;
    t.base = im->base;
    t.base_slot = im->jit_slot;
""","""    t.rec_fl = fl;
    t.base = im ? im->base : 0;
    t.base_slot = im ? im->jit_slot : NULL;
"""))
# "Where is this thread's variable?" (a thread-local descriptor's thunk) was a trap: out of the translated code, through the dispatcher, back in. .NET asks 70 million times
# while Rhino opens. Now it is a block like any other in the table, written by hand: the descriptor's key names the slot of the thread's block, as in libdyld's tlv_get_addr.
# x0 is stored before pc: whoever stops the thread in between sees the thunk's address, never the caller's with the old x0. No block yet (first use in this thread): the trap makes it.
edit('src/translate/jit.c',
("static void *stale_stub; ","static void *tlv_stub;                /* tlv_get_addr for a thread that has its block (hao_jit_tlv) */\nstatic void *stale_stub; "),
("""    size_t probe_end = xb_len(&b);
    stale_stub = b.p;       /* as the end""","""    size_t probe_end = xb_len(&b);
    tlv_stub = b.p;
    x_mov_ld(&b, 8, RDI, xm(RBX, 0 * 8 + (int32_t)offsetof(hao_cpu, x)));
    x_mov_ld(&b, 8, RCX, xm(RDI, 8));
    static const uint8_t gs_rcx[] = {0x65, 0x48, 0x8B, 0x0C, 0xCD, 0, 0, 0, 0};   /* mov rcx, gs:[rcx * 8]: pthread_getspecific */
    for (unsigned k = 0; k < sizeof gs_rcx; k++) xb_u8(&b, gs_rcx[k]);
    x_test_rr(&b, 1, RCX, RCX);
    size_t tlv_first = x_jcc8(&b, XCC_E);
    x_alu_rm(&b, XADD, 1, RCX, xm(RDI, 16));
    x_mov_ld(&b, 8, RAX, xm(RBX, 30 * 8 + (int32_t)offsetof(hao_cpu, x)));
    x_mov_st(&b, 8, xm(RBX, 0 * 8 + (int32_t)offsetof(hao_cpu, x)), RCX);
    x_mov_st(&b, 8, xm(RBX, CPU_OFF_PC), RAX);
    jc_index(&b);
    x_mov_ld(&b, 8, RCX, xmi(R12, RDX, 2, 0));
    x_alu_rm(&b, XCMP, 1, RAX, xm(RCX, 0));
    x_patch32(&b, x_jcc32(&b, XCC_NE), probe_at);
    x_jmp_m(&b, xm(RCX, 8));
    x_patch8(&b, tlv_first, xb_len(&b));
    stale_stub = b.p;       /* as the end"""),
("void hao_jit_alias(uint64_t entry, uint64_t guest)\n","""/* the trap of an image's thread-local variables gets a block (trap_tlv_get, at a thread's first use) */
void hao_jit_tlv(uint64_t thunk)
{
    if (!hao_use_jit || !table || !tlv_stub || lookup(thunk)) return;
    hao_crit_enter();
    pthread_mutex_lock(&jit_lock);
    if (!lookup(thunk)) insert(thunk, tlv_stub);
    pthread_mutex_unlock(&jit_lock);
    hao_crit_leave();
}

void hao_jit_alias(uint64_t entry, uint64_t guest)
"""))
edit('src/bridge/abi/interpose.c',
("typedef struct { uint64_t thunk, key, offset; } tlv_desc;\n","typedef struct { uint64_t thunk, key, offset; } tlv_desc;\nvoid hao_jit_tlv(uint64_t thunk);\n"),
("        pthread_setspecific(key, blk);\n        hao_crit_leave();\n    }\n    t->cpu.x[0]","        pthread_setspecific(key, blk);\n        hao_crit_leave();\n        hao_jit_tlv(d->thunk);\n    }\n    t->cpu.x[0]"))
# .NET files that hold no ready code are compiled by .NET at every start. tools/dotnet_ahead.py does it once, into a folder of our own; a program that opens such a file for reading
# gets that copy. The copy carries the time of the file it was made from: another time (an update), no copy. The app itself is not changed.
edit('src/bridge/abi/interpose.c',
("static void trap_intvar(hao_thread *t, uint64_t idx)\n","""#ifndef BLADE_DOTNET
#define BLADE_DOTNET "/Library/Apple/usr/lib/hao/dotnet"
#endif
static bool dotnet_copy(const char *path, uint64_t flags, char *out, size_t n)
{
    size_t l = path ? strlen(path) : 0;
    if (l < 5 || path[0] != '/' || (flags & (O_ACCMODE | O_CREAT | O_TRUNC)) || (strcasecmp(path + l - 4, ".dll") && strcasecmp(path + l - 4, ".rhp") && strcasecmp(path + l - 4, ".gha"))) return false;
    struct stat a, b;
    if ((size_t)snprintf(out, n, "%s%s", BLADE_DOTNET, path) >= n) return false;
    return !stat(out, &b) && S_ISREG(b.st_mode) && (b.st_uid == 0 || b.st_uid == geteuid()) && !(b.st_mode & (S_IWGRP | S_IWOTH)) &&
           !stat(path, &a) && a.st_mtimespec.tv_sec == b.st_mtimespec.tv_sec;
}
static void trap_intvar(hao_thread *t, uint64_t idx)
"""),
("    typedef uint64_t (*fn9)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);\n    c->x[0]","""    char copy[1200];
    if (strstr(m->name, "_open") && m->nfixed == 2 && m->nextra == 1 && strcmp(m->name, "_shm_open")) {
        int e = errno;
        if (dotnet_copy((const char *)(uintptr_t)a[0], a[1], copy, sizeof copy)) a[0] = (uint64_t)(uintptr_t)copy;
        errno = e;
    }
    typedef uint64_t (*fn9)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    c->x[0]"""))
# Every Apple chip has these, and hao runs them (tests/arm_isa.c), but a program that asked was told "no such name". .NET then throws away every file of ready code (all are made for
# the M1) and compiles everything again at each start: 37000 methods for Rhino 9. Only what tests/arm_isa.c runs is listed.
edit('src/translate/hostcpu.c',
("""    {"hw.optional.arm.FEAT_CRC32", 1, NULL, false},
""","""    {"hw.optional.arm.FEAT_CRC32", 1, NULL, false},
    {"hw.optional.armv8_1_atomics", 1, NULL, false},
    {"hw.optional.arm.FEAT_LSE", 1, NULL, false},
    {"hw.optional.arm.FEAT_RDM", 1, NULL, false},
    {"hw.optional.arm.FEAT_DotProd", 1, NULL, false},
    {"hw.optional.arm.FEAT_LRCPC", 1, NULL, false},
    {"hw.optional.arm.FEAT_LRCPC2", 1, NULL, false},
    {"hw.optional.arm.FEAT_AES", 1, NULL, false},
    {"hw.optional.arm.FEAT_PMULL", 1, NULL, false},
    {"hw.optional.arm.FEAT_SHA1", 1, NULL, false},
    {"hw.optional.arm.FEAT_SHA256", 1, NULL, false},
"""))

# .NET first makes quick code that takes notes about itself and optimises later. Taking notes is slow here (a call out of the loop for each step): off, unless the user or the app says otherwise.
edit('src/bridge/abi/interpose.c',
("""void hao_tlv_setup(hao_image *img)
{
""","""void hao_tlv_setup(hao_image *img)
{
    const char *file = img->path ? strrchr(img->path, '/') : NULL;
    if (file && !strcmp(file, "/libcoreclr.dylib")) {   /* before its first code runs */
        setenv("DOTNET_TieredPGO", "0", 0);
        setenv("DOTNET_TC_QuickJitForLoops", "0", 0);
    }
"""))
# --- the ARM library cache is opened with less work (2026-12-27)
# Whether a library is in it needs the names only. The table of address ranges reads the header of each of its 4141 libraries, all over 6.9 GB:
# 14 ms for each program, and most of a second for launchd at the start, when nothing is in memory yet. Only loading one from it needs that.
# The names lie together in the file: one read for all of them, not one for each.
edit('src/loader/dsc.c',
("""            for (uint32_t k = 0; k < ic; k++) {
                char p[1024];
                ssize_t pn = pread(fd, p, sizeof p - 1, u32(ii + 32 * k + 24));
                if (pn <= 0) continue;
                p[pn] = 0;
                D.images[D.nimages].addr = u64(ii + 32 * k);
                D.images[D.nimages].path = hao_alloc_check(strdup(p), "shared cache tables");
""","""            uint32_t first = UINT32_MAX, last = 0;
            for (uint32_t k = 0; k < ic; k++) {
                uint32_t o = u32(ii + 32 * k + 24);
                if (o < first) first = o;
                if (o > last) last = o;
            }
            /* names stays: the paths point into it */
            size_t span = ic && last - first < (8u << 20) ? (size_t)(last - first) + 1024 : 0;
            char *names = span ? malloc(span + 1) : NULL;
            ssize_t have = names ? pread(fd, names, span, first) : 0;
            if (have > 0) names[have] = 0;
            for (uint32_t k = 0; k < ic; k++) {
                char p[1024];
                uint32_t o = u32(ii + 32 * k + 24);
                char *name;
                if (have > 0 && (size_t)(o - first) < (size_t)have) {
                    name = names + (o - first);
                    if (strnlen(name, sizeof p) >= sizeof p) name[sizeof p - 1] = 0;
                } else {
                    ssize_t pn = pread(fd, p, sizeof p - 1, o);
                    if (pn <= 0) continue;
                    p[pn] = 0;
                    name = hao_alloc_check(strdup(p), "shared cache tables");
                }
                D.images[D.nimages].addr = u64(ii + 32 * k);
                D.images[D.nimages].path = name;
"""),
("static bool dsc_open(void)\n{\n    if (D.state) return D.state > 0;\n    D.state = -1;\n","""/* The files and the names of the libraries. D.state stays 0: whoever looks at that needs the ranges too. */
static bool dsc_names(void)
{
    static int names;
    if (names) return names > 0;
    names = -1;
"""),
("""        build_ranges();
        read_objc_opts();
        sel_range();
        D.state = 1;
        if (hao_verbose)
            fprintf(stderr, "hao: arm64e""","""        names = 1;
        if (hao_verbose)
            fprintf(stderr, "hao: arm64e"""),
("static int find_image(const char *path)\n{\n","""static bool dsc_open(void)
{
    if (D.state) return D.state > 0;
    D.state = -1;
    if (!dsc_names()) return false;
    build_ranges();
    read_objc_opts();
    sel_range();
    D.state = 1;
    return true;
}

static int find_image(const char *path)
{
"""),
("    bool r = dsc_open() && find_image(path) >= 0;\n","    bool r = dsc_names() && find_image(path) >= 0;\n"))
# The lists of Swift values that Intel and ARM code store in different bits: hao's are for macOS 27.2.1 and a row counts for one exact build of a library, so none counted on 27.3.1.
# --- A program's own operator new and delete count for the C++ library too (the C++ standard's rule, and dyld's). The ARM C++ library was bound to macOS's,
# so memory from one was freed by the other: harmless with malloc behind both, a crash in programs with an allocator of their own (tests/arm_new.cpp).
edit('src/loader/runtime.c',('''/* A symbol of a native-backed cache library, for dsc.c's binder. */
''','''/* What the program itself defines: the function's address, else 0. */
static uint64_t own_function(const char *sym)
{
    size_t n;
    uint64_t a = 0;
    hao_image **ims = images_in_order(&n);      /* the program itself first */
    for (size_t i = 0; i < n && !a; i++) {
        int ord = 0;
        const char *imp = NULL;
        if (!strncmp(ims[i]->path, "/usr/lib/", 9) || !strncmp(ims[i]->path, "/System/", 8)) continue;
        if (hao_image_export_info(ims[i], sym, &a, &ord, &imp) != HAO_EXPORT_ADDR) a = 0;
    }
    free(ims);
    return a;
}

/* operator new(size, type, align) and delete(p, type, size, align) for a program that has them without the type or size: the alignment moves. */
static void trap_new_delete_align(hao_thread *t, uint64_t arg)
{
    const uint64_t *w = (const uint64_t *)(uintptr_t)arg;
    const uint64_t a[2] = {t->cpu.x[0], t->cpu.x[w[1]]};
    const uint64_t r = hao_call_guest(t, w[0], a, 2);
    t->cpu.x[0] = r;
    t->cpu.pc = t->cpu.x[30];
}

static bool own_new_delete(const char *sym, uint64_t *addr)
{
    static const char TYPE[] = "St19__type_descriptor_t", ALIGN[] = "St11align_val_t", NOTHROW[] = "RKSt9nothrow_t";
    const bool make = !strncmp(sym, "__Znwm", 6) || !strncmp(sym, "__Znam", 6), end = !strncmp(sym, "__ZdlPv", 7) || !strncmp(sym, "__ZdaPv", 7);
    if (!make && !end) return false;
    const char *r = sym + (make ? 6 : 7);
    const bool typed = !strncmp(r, TYPE, sizeof TYPE - 1);
    if (typed) r += sizeof TYPE - 1;
    const bool sized = end && *r == 'm';
    r += sized;
    const bool align = !strncmp(r, ALIGN, sizeof ALIGN - 1);
    if (align) r += sizeof ALIGN - 1;
    const bool quiet = !strcmp(r, NOTHROW);
    if (quiet) r += sizeof NOTHROW - 1;
    if (*r) return false;
    const uint64_t same = own_function(sym);
    if (same) { *addr = same; return true; }
    /* the C++ standard's defaults: without a type, without a size, never-throwing by the ordinary one, arrays by the single one */
    const int from = 1 + typed + sized;
    for (int array = sym[4] == 'a'; array >= 0; array--) {
        for (int k = 0; k < 4; k++) {
            const bool q = quiet && !(k & 1), z = sized && !(k & 2);
            char name[96];
            if ((k & 1 && !quiet) || (k & 2 && !sized)) continue;
            snprintf(name, sizeof name, make ? "__Zn%sm%s%s%s" : "__Zd%sPv%s%s%s", array ? "a" : make ? "w" : "l", z ? "m" : "", align ? ALIGN : "", q ? NOTHROW : "");
            const uint64_t a = own_function(name);
            if (!a) continue;
            if (!align || from == 1 + z) { *addr = a; return true; }
            uint64_t *w = hao_alloc_check(malloc(2 * sizeof *w), "operator new");
            w[0] = a;
            w[1] = (uint64_t)from;
            *addr = hao_trap_address(sym, trap_new_delete_align, (uint64_t)(uintptr_t)w);
            return true;
        }
    }
    return false;
}

/* A symbol of a native-backed cache library, for dsc.c's binder. */
'''),
('''    *ok = true;
    if (interposed(sym, &a, true)) return a;
    void *h = runtime_dlopen(lib,''','''    *ok = true;
    /* The plain two stay macOS's: the ARM C++ library uses them only for the texts of errors, which the Intel libc++abi frees, and for one list of its own
     * (all callers looked at, 26C91). Everything a program can get into its hands goes through the forms with a type or a size. */
    if (strcmp(sym, "__Znwm") && strcmp(sym, "__ZdlPv") && own_new_delete(sym, &a)) return a;
    if (interposed(sym, &a, true)) return a;
    void *h = runtime_dlopen(lib,'''),
("""        for (size_t k = 0; k < n && !hit; k++) hit = guest_lookup(ims[k], name, &a, 0);
        free(ims);
        if (hit) goto out;
""","""        for (size_t k = 0; k < n && !hit; k++) hit = guest_lookup(ims[k], name, &a, 0);
        free(ims);
        if (hao_image_for_addr(a) == NULL && own_new_delete(name, &a)) goto out;     /* found, but macOS's own through the ARM C++ library */
        if (hit) goto out;
"""))

# --- What an ARM program is told about the processor. Only apps on hao's list were told "arm64"; every other ARM program read x86_64 from uname and hw.machine and then fetched or loaded Intel parts into
# itself (Python's add-ons, updaters, build tools). Now every program that is not macOS's own is told arm64. macOS's own keep the truth: kernelmanagerd picks the kernel's files by it. The model, the brand
# string and the family stay this computer's for everybody. A line in native-cpu ("real") still decides for one program.
edit('src/translate/hostcpu.c',
("static bool real_cpu(void)\n{\n    if (native_cpu) return true;\n    if (arm_listed) return false;\n","""static bool apple_ident;  /* signed as com.apple.*: Apple's own tools outside the system too (Xcode) */
static bool from_elsewhere(void)
{
    static int known;     /* 1: macOS's own, 2: from elsewhere */
    int k = __atomic_load_n(&known, __ATOMIC_ACQUIRE);
    if (k) return k == 2;
    if (!hao_main_image || !hao_main_image->path) return false;
    char p[PATH_MAX];
    const int e = errno;
    k = 1;                /* not to be found: the truth */
    if (!apple_ident && realpath(hao_main_image->path, p)) {
        static const char *const own[] = {"/System/", "/usr/", "/bin/", "/sbin/", "/Library/Apple/", "/private/preboot/"};
        k = 2;
        for (size_t i = 0; i < sizeof own / sizeof *own; i++)
            if (!strncmp(p, own[i], strlen(own[i]))) k = 1;
        if (!strncmp(p, "/usr/local/", 11) || !strncmp(p, "/System/Volumes/Data/", 21)) k = 2;
    }
    errno = e;
    __atomic_store_n(&known, k, __ATOMIC_RELEASE);
    return k == 2;
}

static bool real_cpu(void)
{
    if (native_cpu) return true;
    if (arm_listed) return false;
    if (from_elsewhere()) return false;
"""),
("    if (!s || !s->cd || !s->ident) return;\n","    if (!s || !s->cd || !s->ident) return;\n    apple_ident = !strncmp(s->ident, \"com.apple.\", 10);\n"),
("#include <stdlib.h>\n#include <sys/stat.h>\n","#include <stdlib.h>\n#include <limits.h>\n#include <sys/stat.h>\n"),
("""    {"hw.optional.arm.FEAT_SHA256", 1, NULL, false},
""","""    {"hw.optional.arm.FEAT_SHA256", 1, NULL, false},
    {"hw.optional.arm.AdvSIMD", 1, NULL, false},          /* and what the first Apple chip has besides, measured quick here (tests/arm_abilities.c); SHA512 and FlagM are slow and stay unsaid */
    {"hw.optional.neon_fp16", 1, NULL, false},
    {"hw.optional.neon_hpfp", 1, NULL, false},
    {"hw.optional.arm.AdvSIMD_HPFPCvt", 1, NULL, false},
    {"hw.optional.arm.FEAT_FP16", 1, NULL, false},
    {"hw.optional.armv8_2_fhm", 1, NULL, false},
    {"hw.optional.arm.FEAT_FHM", 1, NULL, false},
    {"hw.optional.armv8_3_compnum", 1, NULL, false},
    {"hw.optional.arm.FEAT_FCMA", 1, NULL, false},
    {"hw.optional.arm.FEAT_JSCVT", 1, NULL, false},
    {"hw.optional.arm.FEAT_FRINTTS", 1, NULL, false},
    {"hw.optional.armv8_2_sha3", 1, NULL, false},
    {"hw.optional.arm.FEAT_SHA3", 1, NULL, false},
"""))

# --- An unknown instruction goes to the program's own SIGILL handler, as a brk goes to its SIGTRAP handler: programs try an instruction to see whether it is there, or stop on "udf" on purpose
# (wasm engines). hao ended them with a message. Without a handler that stays.
edit('src/bridge/abi/bridge_x86_64.S',("""_hao_guest_brk:
    int3
    ret
""","""_hao_guest_brk:
    int3
    ret
.globl _hao_guest_udf
.private_extern _hao_guest_udf
_hao_guest_udf:
    ud2
    ret
"""))
edit('include/hao/runtime.h',("void hao_guest_brk(void);","void hao_guest_udf(void);  /* the same with UD2, for SIGILL */\nvoid hao_guest_brk(void);"))
edit('src/loader/runtime.c',("    if (st == HAO_EXIT_BRK && !hao_verbose) {\n","""    if (st == HAO_EXIT_UNDEF || st == HAO_EXIT_UDF) {
        struct sigaction action;
        sigset_t mask;
        if (!hao_sys_sigaction(SIGILL, NULL, &action) && action.sa_handler != SIG_DFL && action.sa_handler != SIG_IGN && action.sa_sigaction != hao_abort_entry &&
            !pthread_sigmask(SIG_SETMASK, NULL, &mask) && !sigismember(&mask, SIGILL)) {
            hao_guest_udf();
            return;
        }
    }
    if (st == HAO_EXIT_BRK && !hao_verbose) {
"""))
edit('src/loader/signals.c',
("    uint64_t pc = c->pc;\n    int8_t xhost[32];\n    bool located = false, at_start = false;","""    const uintptr_t udf_addr = (uintptr_t)hao_guest_udf;
    const bool guest_udf = sig == SIGILL && t->seg && nuc->uc_mcontext->__es.__trapno == 6 && hs->__rip == udf_addr;
    guest_brk = guest_brk || guest_udf;
    uint64_t pc = c->pc;
    int8_t xhost[32];
    bool located = false, at_start = false;"""),
("        fr->si.si_code = 0;  /* Darwin","        fr->si.si_code = guest_udf ? ILL_ILLOPC : 0;  /* Darwin"),
("        hs->__rip = ((uintptr_t)hao_guest_brk + 1);","        hs->__rip = guest_udf ? udf_addr + 2 : ((uintptr_t)hao_guest_brk + 1);"))

# --- Callbacks that get a structure by value (CMTime, 24 bytes: by reference on ARM, on the stack on Intel), handed over inside a structure or plainly.
# Without their own signature the program took a stray register for the address of the time and crashed: every program that has macOS decode video
# (VTDecompressionSessionCreate), media queues, MIDI. Found by reading every callback type of the SDK (27 Dec 2026, tests/arm_callbacks.m).
edit('src/bridge/abi/callbacks.c',
('    uint32_t (*select)(const uint8_t *s, uint32_t *size);\n} cb_layout;','    uint32_t (*select)(const uint8_t *s, uint32_t *size);\n    const char *sig;        /* the signature of the callbacks in sig_slots */\n    uint32_t sig_slots;\n    uint8_t shift;          /* the slots begin here: a structure packed to 4 bytes */\n} cb_layout;'),
('    L_LZMAALLOC  = FIXED(','    /* CoreMedia/CMBufferQueue.h, #pragma pack(4): version, refcon +4, three times, isDataReady, compare */\n    L_CMBUFQ     = {"CMBufferCallbacks", 48, -1, 0, 0, 0x3E, NULL, "{?=qiIq}^v^v", 0xE, 4},\n    L_VTDECOMP   = {"VTDecompressionOutputCallbackRecord", 16, -1, 0, 0, 0x1, NULL, "v^v^viI^v{?=qiIq}{?=qiIq}", 0x1, 0},\n    L_LZMAALLOC  = FIXED('),
('    /* compression streams (the allocator fields are read on every allocation) */','    {"_NSCreateHashTableWithZone", {ARG(0, L_NSHASH)}, true},\n    /* CoreMedia, VideoToolbox, CoreMIDI: callbacks that get or give a CMTime or a MIDI message by value */\n    {"_CMBufferQueueCreate", {ARG(2, L_CMBUFQ)}},\n    {"_VTDecompressionSessionCreate", {ARG(4, L_VTDECOMP)}},\n    {"_VTDecompressionSessionSetMultiImageCallback", {}, .callback_sig = "v^v^viI^v{?=qiIq}{?=qiIq}", .callback_arg = 1},\n    {"_MIDIEventListForEachEvent", {}, .callback_sig = "v^vQ{?=IC[3C][4I]}", .callback_arg = 1},\n    /* compression streams (the allocator fields are read on every allocation) */'),
('''    uint64_t *s = (uint64_t *)(uintptr_t)a;
    if (l->ver >= 0) {''','''    uint64_t *s = (uint64_t *)(uintptr_t)(a + l->shift);
    if (l->ver >= 0) {'''),
('        if (!hao_is_guest_function(g)) continue;\n        uint64_t e = hao_thunk_for(g);','        if (l->sig && (l->sig_slots >> k & 1)) { const uint64_t was = hao_thunk_target(g); const uint64_t code = was ? was : g;\n            if (!hao_is_guest_function(code)) continue;\n            const uint64_t typed = hao_guest_entry_for_sig(code, l->sig);\n            if (typed != g && __atomic_compare_exchange_n(&s[k], &g, typed, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) __atomic_fetch_add(&st_patched, 1, __ATOMIC_RELAXED);\n            continue; }\n        if (!hao_is_guest_function(g)) continue;\n        uint64_t e = hao_thunk_for(g);'),
('''        if (g) t->cpu.x[x] = api->callback_sig[0] == 'v' ?''','''        if (g) t->cpu.x[x] = api->callback_sig[0] == 'v' && !strchr(api->callback_sig, '{') ?'''))

# hao/tables holds the same lists with the rows of 27.3.1 added (tools/swift_tables.py).
for table in sorted((Path(__file__).resolve().parent/'tables').glob('*_gen.inc')):
    text=table.read_text();at=out/'src/gen'/table.name
    if not at.exists():raise SystemExit(f'{table.name}: hao has no such list any more')
    if at.read_text()!=text:at.write_text(text)
# ARM Macs ignore the top byte of a data address; an Intel processor raises a general protection fault (13). Translated code takes the address as it is, for speed: when
# such a fault comes, the one instruction is done by the interpreter, which strips the byte, and the program goes on behind it. A truly bad address faults there too
# and is reported as before. (tests/arm_tagged.c)
edit('include/hao/runtime.h',('    int sig_nest;              /* signal handlers','    void *tag_jb;              /* signals.c hao_tagged_fault: where a fault inside it goes */\n    int sig_nest;              /* signal handlers'))
edit('src/loader/signals.c',('''/* hao_probe_safe: the mask the thread returns to from a handler is its ucontext's */
''','''/* A load or store of translated code through an address with a marked top byte: done here, then on to the
 * next instruction (never returns), or false: not one, or the address is bad without the mark too. */
bool hao_tagged_fault(ucontext_t *uc, int err)
{
    _STRUCT_X86_THREAD_STATE64 *hs = &uc->uc_mcontext->__ss;
    hao_thread *t = hao_current_peek();
    if (!t || !t->seg || uc->uc_mcontext->__es.__trapno != 13 || t->tag_jb) return false;
    hao_cpu *c = &t->cpu;
    if (!c->host_scratch[HAO_SCRATCH_IN_GUEST]) return false;
    uint64_t pc;
    bool in_host, start;
    int8_t xhost[32];
    if (!hao_jit_locate_regs(hs->__rip, &pc, &in_host, xhost, &start)) return false;
    uint32_t i = hao_code_read32(pc);
    if ((i & 0x0A000000) != 0x08000000) return false;           /* loads and stores */
    hao_cpu was = *c;
    jmp_buf jb;
    if (_setjmp(jb)) {
        t->tag_jb = NULL;
        *c = was;
        return false;
    }
    t->tag_jb = jb;
    if (in_host) c->flags = rflags_to_image(hs->__rflags);
    int st = a64_exec(c, i, pc);
    t->tag_jb = NULL;
    if (st != HAO_EXIT_NONE) {
        *c = was;
        return false;
    }
    c->pc = pc + 4;
    c->host_scratch[0] = 0;
    c->host_scratch[HAO_SCRATCH_IN_GUEST] = c->host_scratch[HAO_SCRATCH_HELPER] = 0;
    pthread_sigmask(SIG_SETMASK, &uc->uc_sigmask, NULL);
    errno = err;
    _longjmp(t->seg->jb, 1);
}

/* hao_probe_safe: the mask the thread returns to from a handler is its ucontext's */
'''))
edit('src/loader/runtime.c',('''    /* a read of the arm64 commpage that is not mapped (commpage.c) */
''','''    /* a marked address (signals.c) */
    if (sig == SIGSEGV || sig == SIGBUS) {
        extern bool hao_tagged_fault(ucontext_t *, int);
        hao_thread *t = hao_current_peek();
        if (t && t->tag_jb) _longjmp(t->tag_jb, 1);            /* the access inside it: bad without the mark too */
        if (!hao_crit_depth() && hao_tagged_fault(uc, fe)) return;
    }
    /* a read of the arm64 commpage that is not mapped (commpage.c) */
'''))
# A program file written through a memory mapping (our linker, Go's) counts as "signature not valid" while those pages are in memory, and the kernel then tells no entitlements.
# hao took that for "has the one that forbids our code memory" and interpreted the whole program: 37.5 s instead of 0.5. Only Apple's own programs have it; they are never written so.
edit('src/translate/jit.c',('''            if (der && (errno == EINVAL || errno == ENOTSUP)) return false;
''','''            if (der && (errno == EINVAL || errno == ENOTSUP)) return false;
            uint32_t state = 1;
            if (errno == EINVAL && csops(getpid(), 0 /* CS_OPS_STATUS */, &state, sizeof state) == 0 && !(state & 1 /* CS_VALID */)) return false;
'''))
# C++ types that several files carry a copy of (templates, classes in header files): on ARM the name of such a type has bit 63 set and is compared as text; Intel's
# libc++abi (dynamic_cast, catch) compares only the pointers, found no match, and crashed on the marked pointer when it wanted to print the name. Now all names with the same
# text get the pointer of the first one, still marked: Intel's library finds the match, ARM code sees what it expects. (tests/arm_types.cpp; found with Affinity)
edit('src/loader/macho.c',('#include <errno.h>\n','#include <dlfcn.h>\n#include "hao/runtime.h"\n#include <errno.h>\n'),
('    bool finished, failed, map_only, writes_applied;\n','    bool finished, failed, map_only, writes_applied;\n    uint64_t *names;            /* places of pointers with bit 63: names of C++ types, perhaps */\n    size_t name_count, name_capacity;\n'),
('/* Library ordinal from an import entry: 1..n dependencies, 0 self, and the\n','''static inline void type_name_seen(fixup_plan *plan, uint64_t loc, uint64_t value)
{
    if (value >> 56 != 0x80) return;
    if (reserve_fixups((void **)&plan->names, &plan->name_capacity, plan->name_count + 1, sizeof *plan->names)) plan->names[plan->name_count++] = loc;
}

/* One pointer for equal names of C++ types in all guest images (images are never unloaded). A name counts when the
 * word before it is a type_info's vtable pointer in libc++abi. */
static void type_names_join(hao_image *img, fixup_plan *plan)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static uint64_t vt[9];
    static struct { uint32_t hash; uint64_t name; } *tab;
    static size_t cap, used;
    if (!plan->name_count) return;
    hao_crit_enter();
    pthread_mutex_lock(&lock);
    if (!vt[0]) {
        static const char *const n[9] = {"17__class", "20__si_class", "21__vmi_class", "19__pointer", "29__pointer_to_member", "20__function", "17__array", "16__enum", "23__fundamental"};
        for (int i = 0; i < 9; i++) {
            char s[80];
            snprintf(s, sizeof s, "_ZTVN10__cxxabiv1%s_type_infoE", n[i]);
            void *p = dlsym(RTLD_DEFAULT, s);
            vt[i] = p ? (uint64_t)(uintptr_t)p + 16 : 0;
            if (!p) { vt[0] = 0; break; }      /* not loaded yet */
        }
    }
    for (size_t k = 0; k < plan->name_count; k++) {
        uint64_t loc = plan->names[k], v, t;
        memcpy(&v, (void *)(uintptr_t)loc, 8);
        memcpy(&t, (void *)(uintptr_t)(loc - 8), 8);
        bool ours = false;
        for (int i = 0; i < 9; i++) ours |= t && t == vt[i];
        uint64_t a = v & ((1ull << 56) - 1);
        if (!ours || v >> 56 != 0x80 || a < img->base || a >= img->base + img->vmsize) continue;
        const char *s = (const char *)(uintptr_t)a;
        uint32_t h = 2166136261u;
        for (const char *c = s; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
        if (used * 2 >= cap) {
            size_t n = cap ? cap * 2 : 1024;
            __typeof__(tab) m = calloc(n, sizeof *m);
            if (!m) break;
            for (size_t i = 0; i < cap; i++)
                if (tab[i].name) {
                    size_t j = tab[i].hash & (n - 1);
                    while (m[j].name) j = (j + 1) & (n - 1);
                    m[j] = tab[i];
                }
            free(tab);
            tab = m;
            cap = n;
        }
        size_t j = h & (cap - 1);
        while (tab[j].name && (tab[j].hash != h || strcmp((const char *)(uintptr_t)tab[j].name, s))) j = (j + 1) & (cap - 1);
        if (!tab[j].name) {
            tab[j].hash = h;
            tab[j].name = a;
            used++;
        } else if (tab[j].name != a) {
            v = tab[j].name | 1ull << 63;
            memcpy((void *)(uintptr_t)loc, &v, 8);
        }
    }
    pthread_mutex_unlock(&lock);
    hao_crit_leave();
    plan->name_count = 0;
}

/* Library ordinal from an import entry: 1..n dependencies, 0 self, and the
'''),
('                    fnslot_seen(img, loc, val);\n','                    fnslot_seen(img, loc, val);\n                    type_name_seen(plan, loc, val);\n'),
('''        memcpy((void *)(uintptr_t)write->location, &value, sizeof value);
''','''        memcpy((void *)(uintptr_t)write->location, &value, sizeof value);
        if (write->import_index == SIZE_MAX) type_name_seen(plan, write->location, value);
'''),
('    plan->writes_applied = true;\n','    type_names_join(img, plan);\n    plan->writes_applied = true;\n'))
t=done['src/loader/macho.c'];t=t.replace('    free(plan.writes);\n','    free(plan.writes);\n    free(plan.names);\n')      # both ways out
done['src/loader/macho.c']=t;(out/'src/loader/macho.c').write_text(t)
# Functions no list describes share one general plan, which has no room for our marks (leaf_name, object_mask): a marked one gets its own.
edit('src/bridge/abi/bridge.c',("                 !tmp->why && !tmp->redirect && !tmp->swift_enum && !tmp->swiftcall &&\n","                 !tmp->why && !tmp->redirect && !tmp->swift_enum && !tmp->swiftcall && !tmp->leaf && !tmp->objraw && !(tmp->flags & HAO_PLAN_MASKED) &&\n"))

# Which register a floating-point or vector instruction means. Every one that wrote to or read v8 (mov v8, v0) and even a comparison with zero
# passed for one of x8, and the search for "takes the address of its result in x8" gave up. A SwiftUI closure that gets a number and keeps it
# in v8 then wrote its view into a scratch area: Cmd-Shift-5 ended each time (tests/test_new_translator.py test_result_address_after_vectors).
edit('src/translate/a64_regs.c',
('static int effect(uint32_t i, int64_t *off)',
"""/* Floating point and vectors: only the moves and conversions to and from general registers name one. */
static int simd(uint32_t i)
{
    unsigned opcode = (i >> 16) & 7, rmode = (i >> 19) & 3, type = (i >> 22) & 3;
    bool general = opcode < 2 || !rmode || (opcode > 5 && rmode == 1 && type == 2) || (opcode == 6 && rmode == 3 && type == 1);   /* others: number to number */
    if (!general && (i & 0x7F20FC00) == 0x1E200000) return 0;
    if ((i & 0x7F20FC00) == 0x1E200000 || (i & 0x7F200000) == 0x1E000000)   /* FCVT*, SCVTF, UCVTF, FMOV, FJCVTZS; with fixed point */
        return opcode == 2 || opcode == 3 || opcode == 7 ? (f(i, 5) == 8 ? R : 0) : (f(i, 0) == 8 ? W : 0);
    if ((i & 0xBFE08400) == 0x0E000400)                                      /* DUP, INS from a general register; SMOV, UMOV to one */
        switch ((i >> 11) & 15) {
        case 1: case 3: return f(i, 5) == 8 ? R : 0;
        case 5: case 7: return f(i, 0) == 8 ? W : 0;
        }
    return 0;
}

static int effect(uint32_t i, int64_t *off)"""),
('    case 0x7: case 0xF: return f(i, 0) == 8 || f(i, 5) == 8 ? STOP : 0;   /* SIMD and FP: GPRs only as Rd or Rn */','    case 0x7: case 0xF: return simd(i);'))
# Beginnings of functions that the compiler shares ("outlined": save the registers, return) are called before x8 is read. When such a piece
# comes back without having written x8, the caller still has it, so the search goes on there. No ordinary call leaves x8 to be read.
edit('src/translate/a64_regs.c',
('static bool walk(a64_fetch_fn fetch, void *ctx, uint64_t pc, int depth, int *budget)\n','enum { NO, YES, BACK };   /* BACK: returned, x8 as it was */\nstatic int walk(a64_fetch_fn fetch, void *ctx, uint64_t pc, int depth, int *budget)\n'),
('if (--*budget < 0 || !fetch(ctx, pc, &i)) return false;\n','if (--*budget < 0 || !fetch(ctx, pc, &i)) return NO;\n        if (i == 0xD65F03C0 || i == 0xD65F0BFF || i == 0xD65F0FFF) return BACK;   /* RET, RETAA, RETAB */\n'),
('        if (e & R) return true;\n        if (e & (W | STOP)) return false;\n','        if (e & R) return YES;\n        if (e & (W | STOP)) return NO;\n'),
('''         * reads it first. After the call x8 is the callee's (caller-saved), so the walk ends here. */
        if (e & CALL) return depth < 4 && walk(fetch, ctx, pc + (uint64_t)off, depth + 1, budget);
        if ((e & BOTH) && depth < 4 && walk(fetch, ctx, pc + (uint64_t)off, depth + 1, budget)) return true;
''','''         * reads it first. After the call x8 is the callee's (caller-saved), so the walk ends here, unless
         * the callee is a shared beginning that comes back with x8 untouched. */
        if (e & CALL) {
            int r = depth < 4 ? walk(fetch, ctx, pc + (uint64_t)off, depth + 1, budget) : NO;
            if (r != BACK) return r;
        }
        if ((e & BOTH) && depth < 4 && walk(fetch, ctx, pc + (uint64_t)off, depth + 1, budget) == YES) return YES;
'''),
('    return walk(fetch, ctx, entry, 0, &budget);','    return walk(fetch, ctx, entry, 0, &budget) == YES;'))

# --- Checks made at every call into Intel code (28 December 2026, a sample of WindowManager while a window moves: 7 % and 3 % of its time).
# "Is one of nine registers a Swift object of the program?": the filter had 65536 places for up to 32768 objects that never leave it, so in a program that has run for
# a while up to 4 of 10 other addresses passed and were looked up in a table of a megabyte. Eight times the places (64 KB, only in programs with such objects), and the
# nine range checks without a branch each.
edit('src/bridge/swift/swiftobjects.c',
('static uint64_t object_bits[1024];\n','static uint64_t object_bits[8192];\n'),
('0x9E3779B97F4A7C15ull) >> 48); }\nstatic size_t hash','0x9E3779B97F4A7C15ull) >> 45); }\nstatic size_t hash'),
('''    for (int k = 0; k < 8; k++)
        if (maybe_object(t->cpu.x[k], lo, hi)) prepare(t, t->cpu.x[k]);
    if (maybe_object(t->cpu.x[20], lo, hi)) prepare(t, t->cpu.x[20]);   /* native swiftself is outside the C argument mask */
''','''    if (lo > hi) return;
    uint64_t span = hi - lo;
    unsigned in = 0;
    for (unsigned k = 0; k < 8; k++) in |= (unsigned)((t->cpu.x[k] - lo <= span) & !(t->cpu.x[k] & 7)) << k;
    in |= (unsigned)((t->cpu.x[20] - lo <= span) & !(t->cpu.x[20] & 7)) << 20;   /* native swiftself is outside the C argument mask */
    for (; in; in &= in - 1) {
        uint64_t a = t->cpu.x[__builtin_ctz(in)];
        if (maybe_object(a, lo, hi)) prepare(t, a);
    }
'''))
# "Is the target one of the functions that copy Swift values?": nearly always no. 4 KB of bits answer that before the table is asked. A bit is set before its entry shows.
edit('src/bridge/swift/swiftvalue.c',
('static hao_gmap witness_pcs = HAO_GMAP_INIT(2, 1, 8, 16);\n','''static hao_gmap witness_pcs = HAO_GMAP_INIT(2, 1, 8, 16);
static uint64_t witness_filter[512];
static inline unsigned witness_bit(uint64_t pc) { return (unsigned)((pc * 0x9E3779B97F4A7C15ull) >> 49); }
'''),
('    if (fresh) { e[1] = 1ull << slot; hao_gmap_publish1(&witness_pcs,e,pc); }\n','''    if (fresh) {
        unsigned b = witness_bit(pc);
        __atomic_fetch_or(&witness_filter[b >> 6],1ull << (b & 63),__ATOMIC_RELEASE);
        e[1] = 1ull << slot; hao_gmap_publish1(&witness_pcs,e,pc);
    }
'''),
('''    hao_cpu *c = &t->cpu;
    const uint64_t *e = hao_gmap_get1(&witness_pcs,pc);
    if (!e) return false;
''','''    unsigned b = witness_bit(pc);
    if (!(__atomic_load_n(&witness_filter[b >> 6],__ATOMIC_ACQUIRE) >> (b & 63) & 1)) return false;
    hao_cpu *c = &t->cpu;
    const uint64_t *e = hao_gmap_get1(&witness_pcs,pc);
    if (!e) return false;
'''))

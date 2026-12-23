// Runs parts of the finished NVRM kext in an ordinary program: loads the Mach-O kext, joins its imports to stand-ins, calls a function by name.
//   nvidia_rehearse NVRM _rm_init_rm      A crash names the place inside the kext. No chip, no kernel, no privileges.
#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach-o/reloc.h>
#include <mach-o/x86_64/reloc.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/ucontext.h>
#include <time.h>
#include <unistd.h>

static uint8_t *image;                  // where address 0 of the kext lies
static struct nlist_64 *symbols;
static const char *names;
static uint32_t count;

static const char *place(uint64_t at, uint64_t *off)
{
	const char *best = "?";
	uint64_t from = 0;
	for (uint32_t i = 0; i < count; i++) {
		if ((symbols[i].n_type & N_TYPE) == N_SECT && !(symbols[i].n_type & N_STAB) && symbols[i].n_value <= at && symbols[i].n_value >= from) {
			from = symbols[i].n_value;
			best = names + symbols[i].n_un.n_strx;
		}
	}
	*off = at - from;
	return best;
}
static void show(const char *what, uint64_t rip, uint64_t rbp)
{
	uint64_t off;
	printf("%s\n", what);
	for (int i = 0; i < 24; i++) {
		if (rip >= (uint64_t)image && rip < (uint64_t)image + (64u << 20)) {
			const char *n = place(rip - (uint64_t)image, &off);
			printf("   %s + %#llx\n", n, off);
		} else {
			Dl_info d = {0};
			dladdr((void *)rip, &d);
			printf("   outside: %s\n", d.dli_sname ? d.dli_sname : "?");
		}
		if (rbp < 0x1000 || (rbp & 7)) break;
		rip = ((uint64_t *)rbp)[1];
		rbp = ((uint64_t *)rbp)[0];
	}
}
static void fell(int sig, siginfo_t *info, void *c)
{
	const ucontext_t *u = c;
	// What only a kernel may do: answered here, and said.
	const uint8_t *code = (const uint8_t *)u->uc_mcontext->__ss.__rip;
	if ((uint64_t)code >= (uint64_t)image && (uint64_t)code < (uint64_t)image + (64u << 20)) {
		uint64_t off, *reg = (uint64_t *)&u->uc_mcontext->__ss.__rax;
		const char *n = place((uint64_t)code - (uint64_t)image, &off);
		if (code[0] == 0x0f && code[1] == 0x20) {               // mov %crN,%reg
			printf("(kernel only) %s reads cr%d\n", n, code[2] >> 3 & 7);
			static const int order[8] = {0, 2, 3, 1, 7, 6, 5, 4};   // rax rcx rdx rbx rsp rbp rsi rdi in __ss
			reg[order[code[2] & 7]] = (code[2] >> 3 & 7) == 4 ? 0x3606e0 : 0x80010033;
			((ucontext_t *)u)->uc_mcontext->__ss.__rip += 3;
			return;
		}
		if (code[0] == 0x0f && code[1] == 0x32) {               // rdmsr
			printf("(kernel only) %s reads msr %#llx\n", n, u->uc_mcontext->__ss.__rcx);
			((ucontext_t *)u)->uc_mcontext->__ss.__rax = ((ucontext_t *)u)->uc_mcontext->__ss.__rdx = 0;
			((ucontext_t *)u)->uc_mcontext->__ss.__rip += 2;
			return;
		}
		if ((code[0] == 0x0f && (code[1] == 0x22 || code[1] == 0x30 || code[1] == 0x09)) || code[0] == 0xfa || code[0] == 0xfb) {
			printf("(kernel only) %s: %02x %02x %02x WRITES cr%d, an msr, or stops interrupts; passed over\n", n, code[0], code[1], code[2], code[2] >> 3 & 7);
			((ucontext_t *)u)->uc_mcontext->__ss.__rip += code[0] == 0x0f ? (code[1] == 0x22 ? 3 : 2) : 1;
			return;
		}
	}
	char text[160];
	snprintf(text, sizeof(text), "CRASH signal %d at address %p", sig, info->si_addr);
	show(text, u->uc_mcontext->__ss.__rip, u->uc_mcontext->__ss.__rbp);
	fflush(stdout);
	_exit(9);
}
static void missing(const char *name)
{
	printf("NEEDS %s\n", name);
	show("called from", (uint64_t)__builtin_return_address(0), (uint64_t)__builtin_frame_address(0));
	fflush(stdout);
	_exit(8);
}
__attribute__((naked)) static void missing_entry(void) { __asm__("pushq %rbp; movq %rsp,%rbp; movq %r11,%rdi; andq $-16,%rsp; call _missing_c; xorl %eax,%eax; movq %rbp,%rsp; popq %rbp; retq"); }
void missing_c(const char *name) __asm__("_missing_c");
void missing_c(const char *name)
{
	// LAX=1: what has no stand-in answers 0, and is named once
	static const char *said[200];
	static int n;
	if (!getenv("LAX")) missing(name);
	for (int i = 0; i < n; i++) if (said[i] == name) return;
	if (n < 200) said[n++] = name;
	uint64_t off, rip = ((uint64_t *)((uint64_t *)__builtin_frame_address(0))[0])[1];
	const char *who = rip >= (uint64_t)image && rip < (uint64_t)image + (64u << 20) ? place(rip - (uint64_t)image, &off) : "?";
	printf("(answers 0) %s, asked by %s\n", name, who);
}

// ---- the kernel's rule: with interrupts off nothing may log, sleep or allocate (our kernel checks it and panics)
static int interrupts = 1, broken;
static uint64_t off_rip[8];
static void note_off(uint64_t rbp) { for (int i = 0; i < 8; i++) { off_rip[i] = 0; if (rbp < 0x1000 || (rbp & 7)) break; off_rip[i] = ((uint64_t *)rbp)[1]; rbp = ((uint64_t *)rbp)[0]; } }
static void rule(const char *what)
{
	if (interrupts || broken >= 12) return;
	broken++;
	printf("RULE BROKEN: %s with interrupts off; they went off in:\n", what);
	for (int i = 0; i < 8 && off_rip[i]; i++) if (off_rip[i] >= (uint64_t)image && off_rip[i] < (uint64_t)image + (64u << 20)) { uint64_t o; const char *n = place(off_rip[i] - (uint64_t)image, &o); printf("      %s + %#llx\n", n, o); }
	show("   and this happened in", (uint64_t)__builtin_return_address(1), ((uint64_t *)__builtin_frame_address(1))[0]);
}
static int k_set_irq(int on) { const int was = interrupts; if (was && !on) note_off((uint64_t)__builtin_frame_address(0)); interrupts = on != 0; return was; }
static int k_get_irq(void) { return interrupts; }
// ---- stand-ins
static int k_kprintf(const char *f, ...) { va_list a; va_start(a, f); int n = vprintf(f, a); va_end(a); return n; }
static void k_IOLog(const char *f, ...) { rule("IOLog"); va_list a; va_start(a, f); vprintf(f, a); va_end(a); }
static void *k_malloc(size_t n) { rule("malloc"); return calloc(1, n ? n : 1); }
static void *k_lock(void) { pthread_mutexattr_t t; pthread_mutexattr_init(&t); pthread_mutexattr_settype(&t, PTHREAD_MUTEX_ERRORCHECK); pthread_mutex_t *m = calloc(1, sizeof(*m)); pthread_mutex_init(m, &t); return m; }
static void k_take(pthread_mutex_t *m) { const int e = pthread_mutex_lock(m); if (e) { printf("LOCK taken twice or broken (%d)\n", e); missing("a lock"); } }
static int k_try(pthread_mutex_t *m) { return pthread_mutex_trylock(m) == 0; }
static void k_give(pthread_mutex_t *m) { if (pthread_mutex_unlock(m)) printf("LOCK given back twice\n"); }
static void k_unlock_free(pthread_mutex_t *m) { pthread_mutex_destroy(m); free(m); }
static uint64_t k_take_irq(pthread_mutex_t *m) { k_take(m); return 0; }
static void k_give_irq(pthread_mutex_t *m, uint64_t s) { (void)s; k_give(m); }
static void *k_self(void) { return (void *)pthread_self(); }
static int k_no(void) { return 0; }
static int k_yes(void) { return 1; }
static void k_nothing(void) {}
static void k_random(void *p, unsigned n) { arc4random_buf(p, n); }
static void k_uptime(uint64_t *t) { *t = mach_absolute_time(); }
static void k_ns(uint64_t a, uint64_t *n) { *n = a; }
static void k_time(uint32_t *s, uint32_t *u) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); *s = (uint32_t)t.tv_sec; *u = (uint32_t)(t.tv_nsec / 1000); }
static void k_time64(uint64_t *s, uint32_t *u) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); *s = (uint64_t)t.tv_sec; *u = (uint32_t)(t.tv_nsec / 1000); }
static void k_sleep(unsigned ms) { rule("sleep"); usleep(ms * 1000); }
static void k_mutex(pthread_mutex_t *m) { rule("a mutex"); k_take(m); }
static void k_panic(const char *f, ...) { va_list a; va_start(a, f); printf("PANIC: "); vprintf(f, a); va_end(a); puts(""); show("from", (uint64_t)__builtin_return_address(0), (uint64_t)__builtin_frame_address(0)); fflush(stdout); _exit(7); }
static int k_cas(uint32_t o, uint32_t n, volatile uint32_t *p) { return __sync_bool_compare_and_swap(p, o, n); }
static int32_t k_add(int32_t v, volatile int32_t *p) { return __sync_fetch_and_add(p, v); }
static int32_t k_inc(volatile int32_t *p) { return __sync_fetch_and_add(p, 1); }
static int32_t k_dec(volatile int32_t *p) { return __sync_fetch_and_sub(p, 1); }
static void *k_rw(void) { pthread_rwlock_t *l = calloc(1, sizeof(*l)); pthread_rwlock_init(l, NULL); return l; }
static void k_rw_read(pthread_rwlock_t *l) { rule("a reader lock"); if (pthread_rwlock_rdlock(l)) missing("a reader's lock"); }
static void k_rw_write(pthread_rwlock_t *l) { rule("a writer lock"); if (pthread_rwlock_wrlock(l)) missing("a writer's lock (taken twice)"); }
static void k_rw_give(pthread_rwlock_t *l) { pthread_rwlock_unlock(l); }
static void k_rw_free(pthread_rwlock_t *l) { pthread_rwlock_destroy(l); free(l); }
static int k_sem_make(void *task, void **out, int policy, int value) { (void)task; (void)policy; int *v = calloc(1, 8); *v = value; *out = v; return 0; }
static int k_sem_wait(int *v) { rule("waiting for a semaphore"); if (*v <= 0) missing("a semaphore nobody will signal"); --*v; return 0; }
static int k_sem_wait_until(int *v, uint64_t t) { (void)t; if (*v <= 0) return 49; --*v; return 0; }
static int k_sem_signal(int *v) { ++*v; return 0; }
static int k_sem_free(void *task, int *v) { (void)task; free(v); return 0; }
static void k_deadline(uint32_t n, uint32_t scale, uint64_t *out) { *out = mach_absolute_time() + (uint64_t)n * scale; }
static void k_interval(uint32_t n, uint32_t scale, uint64_t *out) { *out = (uint64_t)n * scale; }
static void k_name(char *b, int n) { snprintf(b, (size_t)n, "rehearsal"); }
static void k_name_of(int pid, char *b, int n) { (void)pid; k_name(b, n); }
static int64_t k_add64(int64_t v, volatile int64_t *p) { return __sync_fetch_and_add(p, v); }
static int k_casp(void *o, void *n, void *volatile *p) { return __sync_bool_compare_and_swap(p, o, n); }
static void *k_aligned(size_t n, size_t a) { void *p = NULL; posix_memalign(&p, a < 8 ? 8 : a, n); if (p) memset(p, 0, n); return p; }
static void *k_one(void) { return calloc(1, 256); }
static void *k_registers(uint64_t at, uint64_t size, uint32_t mode)
{
	static uint8_t *r;
	if (!r) { r = calloc(1, 16 << 20); *(uint32_t *)r = 0xb77000a1; *(uint32_t *)(r + 0xa00) = 0x177a1000; }
	printf("(pretend chip) registers at %#llx, %#llx bytes, kind %u\n", at, size, mode);
	return at >= 0xa3000000 && at + size <= 0xa4000000 ? r + (at - 0xa3000000) : NULL;
}
// The real firmware files, from private/nvidia-package.
static const void *k_firmware(void *nv, unsigned type, unsigned family, const void **data, uint32_t *size)
{
	char path[200];
	struct stat st;
	(void)nv;
	snprintf(path, sizeof(path), "private/nvidia-package/firmware/%s_ga10x.bin", type == 0 ? "gsp" : "ucodes");
	const int f = open(path, O_RDONLY);
	if (f < 0 || fstat(f, &st)) return NULL;
	void *p = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, f, 0);
	close(f);
	printf("(firmware) kind %u family %u: %s, %lld bytes\n", type, family, path, st.st_size);
	*data = p;
	*size = (uint32_t)st.st_size;
	return p;
}
static uint64_t data_page[512] = {0};
static const int major_version = 25;
static const struct { const char *name; const void *to; } standins[] = {
	{"_kprintf", k_kprintf}, {"_blade_say", k_kprintf}, {"_printf", k_kprintf}, {"_IOLog", k_IOLog}, {"_kern_os_malloc", k_malloc}, {"_IOMallocData", k_malloc}, {"_IOMalloc", k_malloc}, {"_IOMallocZero", k_malloc}, {"_kern_os_free", free}, {"_IOFree", free}, {"_IOFreeData", free},
	{"_IOLockAlloc", k_lock}, {"_IOLockLock", k_mutex}, {"_IOLockTryLock", k_try}, {"_IOLockUnlock", k_give}, {"_IOLockFree", k_unlock_free}, {"_lck_mtx_lock", k_take}, {"_lck_mtx_unlock", k_give}, {"_lck_mtx_try_lock", k_try},
	{"_IOSimpleLockAlloc", k_lock}, {"_IOSimpleLockFree", k_unlock_free}, {"_IOSimpleLockInit", k_nothing}, {"_IOSimpleLockLock", k_take}, {"_IOSimpleLockUnlock", k_give}, {"_lck_spin_lock", k_take}, {"_lck_spin_unlock", k_give},
	{"_IOSimpleLockLockDisableInterrupt", k_take_irq}, {"_IOSimpleLockUnlockEnableInterrupt", k_give_irq}, {"_ml_set_interrupts_enabled", k_set_irq}, {"_ml_get_interrupts_enabled", k_get_irq}, {"_ml_at_interrupt_context", k_no},
	{"_current_thread", k_self}, {"_PE_parse_boot_argn", k_no}, {"_kauth_getuid", k_no}, {"_kauth_cred_get", k_no}, {"_kauth_cred_issuser", k_yes}, {"_read_random", k_random}, {"_clock_get_uptime", k_uptime}, {"_absolutetime_to_nanoseconds", k_ns},
	{"_nanoseconds_to_absolutetime", k_ns}, {"_clock_get_calendar_microtime", k_time64}, {"_clock_get_system_microtime", k_time64}, {"_microtime", k_time}, {"_IOSleep", k_sleep}, {"_IODelay", usleep}, {"_panic", k_panic},
	{"_OSCompareAndSwap", k_cas}, {"_OSAddAtomic", k_add}, {"_OSIncrementAtomic", k_inc}, {"_OSDecrementAtomic", k_dec}, {"_version_major", &major_version}, {"_kernel_task", data_page}, {"_kernel_map", data_page}, {"_sysctl__debug_children", data_page},
	{"_IORWLockAlloc", k_rw}, {"_IORWLockFree", k_rw_free}, {"_IORWLockRead", k_rw_read}, {"_IORWLockWrite", k_rw_write}, {"_IORWLockUnlock", k_rw_give}, {"_lck_rw_lock_shared", k_rw_read}, {"_lck_rw_lock_exclusive", k_rw_write}, {"_lck_rw_done", k_rw_give},
	{"_semaphore_create", k_sem_make}, {"_semaphore_wait", k_sem_wait}, {"_semaphore_wait_deadline", k_sem_wait_until}, {"_semaphore_timedwait", k_sem_wait_until}, {"_semaphore_signal", k_sem_signal}, {"_semaphore_destroy", k_sem_free},
	{"_clock_interval_to_deadline", k_deadline}, {"_clock_interval_to_absolutetime_interval", k_interval},
	{"_proc_selfname", k_name}, {"_proc_name", k_name_of}, {"_OSAddAtomic64", k_add64}, {"_OSCompareAndSwapPtr", k_casp}, {"_IOMallocAligned", k_aligned}, {"_IOFreeAligned", free}, {"_IOMallocPageable", k_aligned}, {"_IOFreePageable", free},
	{"_thread_call_allocate", k_one}, {"_thread_call_allocate_with_options", k_one}, {"_thread_call_enter", k_no}, {"_thread_call_enter_delayed", k_no}, {"_thread_call_cancel", k_yes}, {"_thread_call_free", k_yes}, {"_IORWLockGetMachLock", k_self},
	{"_semaphore_wait_noblock", k_sem_wait}, {"_OSReportWithBacktrace", k_kprintf}, {"_IOLockWakeup_darwin14", k_nothing},
	{"_sysctl_register_oid", k_nothing}, {"_proc_selfpid", k_yes}, {"_kernel_thread_start", k_yes}, {"_thread_deallocate", k_nothing},
};

int main(int argc, char **argv)
{
	if (argc < 3) return 2;
	setvbuf(stdout, NULL, _IOLBF, 0);
	const int f = open(argv[1], O_RDONLY);
	struct stat st;
	if (f < 0 || fstat(f, &st)) { perror("file"); return 2; }
	uint8_t *file = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, f, 0);
	const struct mach_header_64 *h = (void *)file;
	if (h->magic != MH_MAGIC_64 || h->filetype != MH_KEXT_BUNDLE) return 2;
	const struct load_command *c = (void *)(h + 1);
	const struct symtab_command *sy = NULL;
	const struct dysymtab_command *dy = NULL;
	uint64_t top = 0, first = ~0ull;
	const struct load_command *each = c;
	for (uint32_t i = 0; i < h->ncmds; i++, each = (void *)((uint8_t *)each + each->cmdsize)) {
		if (each->cmd == LC_SEGMENT_64) {
			const struct segment_command_64 *s = (void *)each;
			if (s->vmaddr + s->vmsize > top) top = s->vmaddr + s->vmsize;
			if (s->vmsize && s->vmaddr < first) first = s->vmaddr;
		} else if (each->cmd == LC_SYMTAB) sy = (void *)each;
		else if (each->cmd == LC_DYSYMTAB) dy = (void *)each;
	}
	const uint64_t stubs = 16384 * 32;
	uint8_t *room = mmap(NULL, top + stubs, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (room == MAP_FAILED) { perror("room"); return 2; }
	image = room;
	each = c;
	for (uint32_t i = 0; i < h->ncmds; i++, each = (void *)((uint8_t *)each + each->cmdsize)) {
		if (each->cmd != LC_SEGMENT_64) continue;
		const struct segment_command_64 *s = (void *)each;
		memcpy(image + s->vmaddr, file + s->fileoff, s->filesize);
	}
	symbols = (void *)(file + sy->symoff);
	names = (char *)file + sy->stroff;
	count = sy->nsyms;
	uint8_t *stub = room + top;
	uint64_t *where = calloc(count, 8);
	unsigned joined = 0, open_ones = 0;
	for (uint32_t i = 0; i < count; i++) {
		if (symbols[i].n_type & N_STAB) continue;
		if ((symbols[i].n_type & N_TYPE) == N_SECT) { where[i] = (uint64_t)image + symbols[i].n_value; continue; }
		if ((symbols[i].n_type & N_TYPE) != N_UNDF) continue;
		const char *n = names + symbols[i].n_un.n_strx;
		const void *to = NULL;
		for (unsigned k = 0; k < sizeof(standins) / sizeof(standins[0]) && !to; k++) if (!strcmp(standins[k].name, n)) to = standins[k].to;
		if (!to && strncmp(n, "__Z", 3) && n[0] == '_') {
			static const char *const own[] = {"_strlen", "_strcmp", "_strncmp", "_strlcpy", "_strlcat", "_strncpy", "_strcpy", "_strstr", "_strchr", "_memcmp", "_memcpy", "_memmove", "_memset", "_bzero", "_bcopy", "_snprintf", "_vsnprintf", "_sscanf", "_strtoul", "_strtol", "_mach_absolute_time", "_strnlen", "_strnstr", "_strcasecmp", "_strncasecmp", "___stack_chk_guard", "___stack_chk_fail", "_strcat", "_sprintf", "_strrchr", "_strcspn", "_strncat", "___bzero"};
			for (unsigned k = 0; k < sizeof(own) / sizeof(own[0]); k++) if (!strcmp(own[k], n)) to = dlsym(RTLD_DEFAULT, n + 1);
		}
		if (to == data_page || to == &major_version || !strcmp(n, "___stack_chk_guard")) { where[i] = (uint64_t)to; joined++; continue; }
		// movabs $name,%r11 ; movabs $target,%rax-free way: r10 ; jmp *%r10
		where[i] = (uint64_t)stub;
		const uint64_t name = (uint64_t)n, target = to ? (uint64_t)to : (uint64_t)missing_entry;
		stub[0] = 0x49; stub[1] = 0xbb; memcpy(stub + 2, &name, 8);
		stub[10] = 0x49; stub[11] = 0xba; memcpy(stub + 12, &target, 8);
		stub[20] = 0x41; stub[21] = 0xff; stub[22] = 0xe2;
		stub += 32;
		to ? joined++ : open_ones++;
	}
	const struct relocation_info *r = (void *)(file + dy->extreloff);
	unsigned odd = 0;
	for (uint32_t i = 0; i < dy->nextrel; i++) {
		uint8_t *at = image + first + (uint32_t)r[i].r_address;
		const uint64_t to = where[r[i].r_symbolnum];
		if (r[i].r_type == X86_64_RELOC_UNSIGNED && r[i].r_length == 3) *(uint64_t *)at += to;
		else if (r[i].r_pcrel && r[i].r_length == 2) { const int64_t d = (int64_t)(to - ((uint64_t)at + 4)) + *(int32_t *)at; if (d != (int32_t)d) { odd++; continue; } *(int32_t *)at = (int32_t)d; }
		else odd++;
	}
	r = (void *)(file + dy->locreloff);
	for (uint32_t i = 0; i < dy->nlocrel; i++) {
		if (r[i].r_type == X86_64_RELOC_UNSIGNED && r[i].r_length == 3) *(uint64_t *)(image + first + (uint32_t)r[i].r_address) += (uint64_t)image;
		else odd++;
	}
	printf("loaded %llu KB, %u imports joined, %u open, relocations %u and %u, not understood %u\n", top >> 10, joined, open_ones, dy->nextrel, dy->nlocrel, odd);
	// The chip's registers: a page of our own instead of its memory window.
	for (uint32_t i = 0; i < count; i++) {
		if ((symbols[i].n_type & N_TYPE) != N_SECT || (symbols[i].n_type & N_STAB)) continue;
		const char *n = names + symbols[i].n_un.n_strx;
		const void *to = !strcmp(n, "_os_map_kernel_space") ? (void *)k_registers : !strcmp(n, "_os_unmap_kernel_space") || !strcmp(n, "_nv_put_firmware") ? (void *)k_nothing : !strcmp(n, "_nv_get_firmware") ? (void *)k_firmware : NULL;
		if (!to) continue;
		uint8_t *at = image + symbols[i].n_value;
		at[0] = 0x49; at[1] = 0xba; memcpy(at + 2, &to, 8); at[10] = 0x41; at[11] = 0xff; at[12] = 0xe2;
	}
	struct sigaction a = {0};
	a.sa_sigaction = fell;
	a.sa_flags = SA_SIGINFO | SA_ONSTACK;
	stack_t alt = {.ss_sp = malloc(262144), .ss_size = 262144};
	sigaltstack(&alt, NULL);
	for (int s = 1; s < 16; s++) if (s == SIGSEGV || s == SIGBUS || s == SIGILL || s == SIGFPE || s == SIGTRAP) sigaction(s, &a, NULL);
	for (int k = 2; k < argc; k++) {
		uint64_t entry = 0;
		for (uint32_t i = 0; i < count; i++) if ((symbols[i].n_type & N_TYPE) == N_SECT && !(symbols[i].n_type & N_STAB) && !strcmp(names + symbols[i].n_un.n_strx, argv[k])) entry = where[i];
		if (!entry) { printf("no %s\n", argv[k]); return 2; }
		printf("---- %s\n", argv[k]);
		const uint64_t answer = ((uint64_t (*)(void *, void *))entry)(NULL, NULL);
		printf("---- %s returned %#llx\n", argv[k], answer);
	}
	return 0;
}

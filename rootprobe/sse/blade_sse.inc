// SPDX-License-Identifier: MIT
// Included by the build's copy of osfmk/i386/trap.c (tools/root_mount.py, trap_object). Boot argument blade-sse=0: off.
extern void proc_selfname(char *buf, int size);
extern void blade_sse_execute(const void *thunk, void *work);
extern const unsigned char *const blade_sse_table[];

struct sse_host { thread_t thread; int flavor; x86_avx512_state64_t state; };
struct sse_work;
struct sse_align_insn;
static int sse_read(struct sse_host *h, unsigned long long from, void *to, unsigned n) { (void)h; return copyin((user_addr_t)from, to, n); }
static int sse_write(struct sse_host *h, const void *from, unsigned long long to, unsigned n) { (void)h; return copyout(from, (user_addr_t)to, n); }
static int
sse_debugged(struct sse_host *h)        // a debugger's watchpoint must see the program's own access
{
	return h->thread->machine.ids != NULL;
}
static int
sse_get(struct sse_host *h, unsigned char **xmm, unsigned int **mxcsr)
{
	// The widest state the thread has: writing back only the SSE part would clear the upper halves of the YMM registers.
	static const int flavors[3] = { x86_AVX512_STATE64, x86_AVX_STATE64, x86_FLOAT_STATE64 };
	for (int i = 0; i < 3; i++) {
		h->flavor = flavors[i];
		if (fpu_get_fxstate(h->thread, (thread_state_t)&h->state, h->flavor) == KERN_SUCCESS) {
			*xmm = (unsigned char *)&h->state.fpu_xmm0;
			*mxcsr = &h->state.fpu_mxcsr;
			return 1;
		}
	}
	return 0;
}
static int
sse_put(struct sse_host *h)
{
	return fpu_set_fxstate(h->thread, (thread_state_t)&h->state, h->flavor) == KERN_SUCCESS;
}
static void sse_run(struct sse_host *h, const struct sse_align_insn *d, struct sse_work *work);
#include "sse/sse_repair.h"

static void
sse_run(struct sse_host *h, const struct sse_align_insn *d, struct sse_work *work)
{
	(void)h;
	boolean_t was = ml_set_interrupts_enabled(FALSE);
	blade_sse_execute(blade_sse_table[d->operation] + 16 * d->immediate, work);
	ml_set_interrupts_enabled(was);
}

static __attribute__((noinline)) bool
blade_sse(thread_t thread, x86_saved_state64_t *s)
{
	static int on = -1;
	static unsigned long long seen[16];             // each place is reported once, 16 places at most
	static unsigned places;
	if (on < 0) {
		int value = 1;
		PE_parse_boot_argn("blade-sse", &value, sizeof(value));
		on = value;
	}
	if (!on || (s->isf.cs & 3) != 3) {
		return false;
	}
	const unsigned long long reg[16] = { s->rax, s->rcx, s->rdx, s->rbx, s->isf.rsp, s->rbp, s->rsi, s->rdi,
		                             s->r8, s->r9, s->r10, s->r11, s->r12, s->r13, s->r14, s->r15 };
	struct sse_host host;
	host.thread = thread;
	const unsigned length = sse_repair(&host, s->isf.rip, s->isf.rflags, reg);
	if (!length) {
		return false;
	}
	unsigned i = 0;
	while (i < places && i < 16 && seen[i] != s->isf.rip) {
		i++;
	}
	if (i < 16 && i == places) {
		char name[33] = "";
		seen[i] = s->isf.rip;
		places = i + 1;
		proc_selfname(name, sizeof(name));
		printf("blade-sse: %s: address not a multiple of 16 at 0x%llx, carried out\n", name, (unsigned long long)s->isf.rip);
	}
	s->isf.rip += length;
	return true;
}

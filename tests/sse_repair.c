/* Runs rootprobe/sse/sse_repair.h as the kernel does, but in a program. For every form: the chip does the instruction on an address
 * that is a multiple of 16, the repair does it on one that is not; registers and flags must come out the same. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct sse_host { unsigned char xmm[256]; unsigned mxcsr; int debugged, unreadable, readonly, refuse, writes; unsigned long long bad; };
struct sse_work; struct sse_align_insn;
extern void blade_sse_execute(const void *, void *); extern const unsigned char *const blade_sse_table[];
static int sse_read(struct sse_host *h, unsigned long long a, void *to, unsigned n) {
	if ((h->unreadable && n == 16) || (h->bad && a + n > h->bad)) return 14;
	memcpy(to, (void *)a, n); return 0; }
static int sse_write(struct sse_host *h, const void *from, unsigned long long a, unsigned n) { h->writes++; if (h->readonly) return 14; memcpy((void *)a, from, n); return 0; }
static int sse_debugged(struct sse_host *h) { return h->debugged; }
static int sse_get(struct sse_host *h, unsigned char **x, unsigned **m) { *x = h->xmm; *m = &h->mxcsr; return 1; }
static int sse_put(struct sse_host *h) { return !h->refuse; }
static void sse_run(struct sse_host *h, const struct sse_align_insn *d, struct sse_work *w);
#include "../rootprobe/sse/sse_repair.h"
static void sse_run(struct sse_host *h, const struct sse_align_insn *d, struct sse_work *w) { (void)h; blade_sse_execute(blade_sse_table[d->operation] + 16 * d->immediate, w); }
/* probes: rdi = operand, rsi = {xmm0, xmm3, mxcsr}. code: the bare instruction "op 0(%rdi), %xmm3". */
struct probe { const char *name; void (*run)(void *, void *); const unsigned char *code; unsigned long long length; };
extern const struct probe probes[]; extern const unsigned probe_count;
#define OK(x) do { if (!(x)) { printf("FAIL line %d (%s)\n", __LINE__, #x); return 1; } } while (0)
int main(void) {
	_Alignas(64) unsigned char good[64], bad[64], state[64]; unsigned long long reg[16] = {0}; unsigned runs = 0;
	const unsigned csrs[] = {0x1f80, 0x3fc0, 0xdf80};
	for (unsigned i = 0; i < probe_count; i++) for (unsigned m = 0; m < 3; m++) for (unsigned t = 0; t < 6; t++) {
		struct sse_host h = {0}; const struct probe *p = &probes[i];
		srand(i * 77 + t);
		for (unsigned j = 0; j < 64; j++) good[j] = (unsigned char)rand();
		for (unsigned j = 0; j < 256; j++) h.xmm[j] = (unsigned char)rand();
		if (t > 2) { float f[4] = {1.5f, -2.25f, 1e-40f, 3e38f}; double e[2] = {-0.1, 1e308}; memcpy(good, t & 1 ? (void *)f : (void *)e, 16); }
		memcpy(bad + 8, good, 16);
		memcpy(state, h.xmm, 16); memcpy(state + 16, h.xmm + 48, 16); memcpy(state + 32, &csrs[m], 4); h.mxcsr = csrs[m];
		unsigned char before[256]; memcpy(before, h.xmm, 256);
		p->run(good, state); reg[7] = (unsigned long long)(bad + 8);
		unsigned n = sse_repair(&h, (unsigned long long)p->code, 0x202, reg);
		if (n != p->length || memcmp(h.xmm + 48, state + 16, 16) || memcmp(&h.mxcsr, state + 32, 4) || memcmp(bad + 8, good, 16) ||
		    memcmp(h.xmm, before, 48) || memcmp(h.xmm + 64, before + 64, 192)) { printf("FAIL %s case %u/%u length %u of %llu\n", p->name, m, t, n, p->length); return 1; }
		runs++;
	}
	/* everything that must be left to the ordinary fault, with nothing changed */
	static const unsigned char load[] = {0x66,0x41,0x0f,0x28,0x96,0x28,0x03,0,0}, store[] = {0x0f,0x29,0x47,8};      /* movapd 0x328(%r14),%xmm2: Maps */
	_Alignas(64) static unsigned char area[1024]; struct sse_host h, was; for (unsigned j = 0; j < 1024; j++) area[j] = (unsigned char)(j * 7);
	memset(&h, 0, sizeof h); h.mxcsr = 0x1f80; reg[14] = (unsigned long long)area;
	OK(sse_repair(&h, (unsigned long long)load, 0x202, reg) == 9 && !memcmp(h.xmm + 32, area + 0x328, 16));
	for (int c = 0; c < 7; c++) {
		memset(&h, 0x11, sizeof h.xmm); h.mxcsr = 0x1f80; h.debugged = c == 0; h.unreadable = c == 1; h.refuse = 0; h.readonly = 0; h.bad = c == 5 ? (unsigned long long)load + 8 : 0; h.writes = 0;
		if (c == 2) h.mxcsr = 0x1f00;
		reg[14] = (unsigned long long)area + (c == 3 ? 8 : 0); if (c == 4) reg[14] = 0x800000000000ULL;
		was = h; OK(sse_repair(&h, (unsigned long long)load, c == 6 ? 0x302 : 0x202, reg) == 0); OK(!memcmp(&h, &was, sizeof h));
	}
	memset(&h, 0x22, sizeof h.xmm); h.mxcsr = 0x1f80; h.debugged = h.unreadable = h.refuse = h.writes = 0; h.bad = 0; h.readonly = 1; reg[7] = (unsigned long long)area;
	OK(sse_repair(&h, (unsigned long long)store, 0x202, reg) == 0); h.readonly = 0; OK(sse_repair(&h, (unsigned long long)store, 0x202, reg) == 4 && !memcmp(area + 8, h.xmm, 16));
	h.writes = 0; reg[7] = 0x1ff0; OK(sse_repair(&h, (unsigned long long)store, 0x202, reg) == 0 && !h.writes);
	printf("PASS %u forms, %u runs\n", probe_count, runs); return 0;
}

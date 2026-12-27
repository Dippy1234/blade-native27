// Our translated code against hao's own step-by-step interpreter, which its makers compared with a real M4: pieces of real ARM programs with
// random registers.   arm_compare FILE... [-n RECORDS] [-s SEED] [-m CHANGE]      Built and run by tools/arm_compare.sh. Nothing of the files is written anywhere.
#include "hao/cpu.h"
#include "hao/opts.h"
#include "hao/cpufeat.h"
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/ucontext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <mach-o/loader.h>
#include <mach-o/fat.h>
#include <libkern/OSByteOrder.h>
#include <unistd.h>
int hao_jit_exec_code(hao_cpu *c, const uint32_t *code, int n, uint64_t base);
#define MEM 0x400000000ull
#define SIZE 0x10000ull
#define MAXI 24
static sigjmp_buf jb; static volatile int sig, trap; static void on(int s, siginfo_t *i, void *u) { sig = s; trap = ((ucontext_t *)u)->uc_mcontext->__es.__trapno; siglongjmp(jb, 1); }
static uint64_t seed = 1; static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; }
static uint32_t mxcsr;
static uint64_t value(void) {
	static const uint64_t odd[] = {0, 1, ~0ull, 0x8000000000000000, 0x7fffffffffffffff, 0x80000000, 0x7fffffff, 0xffffffff, 63, 64, 32, 31, 0xff, 0x8080808080808080, 0x100000000};
	switch (rnd() % 8) { case 0: return odd[rnd() % 15]; case 1: return rnd() & 0xff; case 2: return rnd() & 0xffffffff; case 3: return rnd();
	default: return MEM + 0x4000 + (rnd() & 0x7ff0) + (rnd() % 4 ? 0 : rnd() & 15); } }
static uint64_t lane(int k) {
	static const uint32_t f[] = {0, 0x80000000, 0x3f800000, 0xbf800000, 0x7f800000, 0xff800000, 0x7fc00000, 0x7f800001, 1, 0x7f7fffff, 0x4f000000, 0xcf000000, 0x4effffff, 0x3f000000, 0x40200000};
	static const uint64_t d[] = {0, 1ull << 63, 0x3ff0000000000000, 0xbff0000000000000, 0x7ff0000000000000, 0xfff0000000000000, 0x7ff8000000000000, 0x7ff0000000000001, 1, 0x43e0000000000000, 0xc3e0000000000000, 0x41dfffffffc00000, 0x3fe0000000000000, 0x4004000000000000};
	switch (k) { case 0: return rnd(); case 1: return (uint64_t)f[rnd() % 15] << 32 | f[rnd() % 15]; case 2: return d[rnd() % 14]; case 3: { float a = (int)rnd() / 65536.f, b = (int)(rnd() % 2001) - 1000; uint32_t x, y; memcpy(&x, &a, 4); memcpy(&y, &b, 4); return (uint64_t)x << 32 | y; }
	case 4: { double a = (int64_t)rnd() / (double)(1ull << (rnd() % 60)); uint64_t x; memcpy(&x, &a, 8); return x; } default: return rnd() & 0x00ff00ff00ff00ff; } }
/* what may differ or leave: system calls, traps, clocks, thread registers, exclusives' monitor is fine, PACGA's stand-in is the same on both sides */
static bool leaves(uint32_t i) {
	if ((i & 0xff000000) == 0xd4000000) return true;                      /* svc, hvc, brk, hlt */
	if ((i & 0xfffff000) == 0xd5032000 || (i & 0xfffff000) == 0xd5033000) return (i & 0xfffff01f) == 0xd503201f && (i >> 5 & 127) < 8 && (i >> 5 & 127) > 0;    /* hints and barriers: not wfe and its like */
	if ((i & 0xffc00000) == 0xd5000000) { uint32_t r = i >> 5 & 0x7fff; return r != (0x5a10) && r != (0x5a20 ) && r != 0x5a21; }   /* only NZCV, FPCR, FPSR */
	if ((i & 0xfc000000) == 0x94000000 || (i & 0xfe000000) == 0xd6000000) return true;   /* bl, br, blr, ret */
	return false; }
static int interp(hao_cpu *c, const uint32_t *code, int n, uint64_t pc) {
	uint64_t end = pc + 4ull * n; c->pc = pc;
	for (int s = 0; s < 4 * n + 4; s++) { if (c->pc == end) return HAO_EXIT_NONE; if (c->pc < pc || c->pc > end || c->pc & 3) return -3;
		int st = a64_exec(c, code[(c->pc - pc) / 4], c->pc); if (st != HAO_EXIT_NONE && st != HAO_EXIT_BRANCH) return st; }
	return -3; }
static uint32_t change(uint32_t i) {      /* the same instruction with other registers or fields */
	switch (rnd() % 4) { case 0: return (i & ~0x1fu) | (rnd() & 31); case 1: return (i & ~0x3e0u) | (rnd() & 31) << 5; case 2: return (i & ~0x1f0000u) | (rnd() & 31) << 16; default: return i ^ 1u << (rnd() % 32); } }
int main(int c, char **v) {
	long want = 200000; int changing = 0, files = 0; const uint32_t *text[64]; size_t words[64];
	for (int k = 1; k < c; k++) {
		if (!strcmp(v[k], "-n")) { want = atol(v[++k]); continue; } if (!strcmp(v[k], "-s")) { seed = strtoull(v[++k], 0, 0) | 1; continue; } if (!strcmp(v[k], "-m")) { changing = atoi(v[++k]); continue; }
		if (!strcmp(v[k], "--cpu")) { uint64_t keep; char why[160]; if (!hao_cpu_profile_parse(v[++k], HAO_CPU_ALL, &keep, why, sizeof why)) return 2; hao_opt.cpu_clear = HAO_CPU_ALL & ~keep; continue; }
		int fd = open(v[k], O_RDONLY); struct stat st; if (fd < 0 || fstat(fd, &st) || files == 64) continue;
		const uint8_t *p = mmap(0, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); if (p == MAP_FAILED) continue; const uint8_t *m = 0;
		if (OSSwapBigToHostInt32(*(uint32_t *)p) == FAT_MAGIC) { const struct fat_header *h = (void *)p; const struct fat_arch *a = (void *)(h + 1); for (uint32_t i = 0; i < OSSwapBigToHostInt32(h->nfat_arch) && i < 8; i++) if (OSSwapBigToHostInt32(a[i].cputype) == 0x0100000c) m = p + OSSwapBigToHostInt32(a[i].offset); }
		else if (*(uint32_t *)p == MH_MAGIC_64 && ((uint32_t *)p)[1] == 0x0100000c) m = p;
		if (!m) continue; const struct mach_header_64 *h = (void *)m; const uint8_t *q = (void *)(h + 1);
		for (uint32_t i = 0; i < h->ncmds; i++) { const struct load_command *l = (void *)q; q += l->cmdsize; if (l->cmd != LC_SEGMENT_64) continue; const struct segment_command_64 *s = (void *)l; const struct section_64 *x = (void *)(s + 1);
			for (uint32_t j = 0; j < s->nsects; j++) if (!strncmp(x[j].sectname, "__text", 16) && x[j].size > 4096) { text[files] = (const uint32_t *)(m + x[j].offset); words[files++] = x[j].size / 4; break; } } }
	if (c == 2 && !strcmp(v[1], "--words")) {      /* words in, the unknown ones out (tools/arm_unknown.py); memory is not touched: a fault means known */
		uint32_t w; struct sigaction q = {.sa_sigaction = on, .sa_flags = SA_SIGINFO}; for (int k = 0; k < 5; k++) sigaction((int[]){SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP}[k], &q, 0);
		while (fread(&w, 4, 1, stdin) == 1) { static hao_cpu s; memset(&s, 0, sizeof s); int st = 0; if (!sigsetjmp(jb, 1)) st = a64_exec(&s, w, 0x500000000ull); if (st == HAO_EXIT_UNDEF) fwrite(&w, 4, 1, stdout); }
		return 0; }
	if (!files) { puts("no ARM code in these files"); return 2; }
	if (mmap((void *)MEM, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0) != (void *)MEM) return 2;   // not MAP_FIXED: macOS 27 ends programs that lay it over nothing
	static uint8_t first[SIZE], after[SIZE]; struct sigaction sa = {.sa_sigaction = on, .sa_flags = SA_SIGINFO}; for (int k = 0; k < 5; k++) sigaction((int[]){SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP}[k], &sa, 0);
	__asm__ volatile("stmxcsr %0" : "=m"(mxcsr)); long ran = 0, faults = 0, undef = 0, bad = 0, flags = 0, left = 0, insns = 0, marked = 0;
	for (long rec = 0; rec < want; rec++) {
		int f = rnd() % files, n = 1 + rnd() % MAXI; if (words[f] <= MAXI) continue; const uint32_t *at = text[f] + rnd() % (words[f] - MAXI); uint32_t code[MAXI];
		for (int k = 0; k < n; k++) { code[k] = at[k]; if (changing && (int)(rnd() % 100) < changing) code[k] = change(at[k]); if (leaves(code[k])) { n = k; break; } }
		if (!n) continue;
		static hao_cpu in, out[2]; memset(&in, 0, sizeof in); for (int k = 0; k < 31; k++) in.x[k] = value(); in.x[31] = MEM + 0x8000 + (rnd() & 0x7f0);
		uint64_t *vec = (uint64_t *)in.v; for (int k = 0; k < 32; k++) { int kind = rnd() % 6; vec[2 * k] = lane(kind); vec[2 * k + 1] = lane(kind); } hao_set_nzcv(&in, rnd() & 15);
		uint32_t fpcr = rnd() % 4 ? 0 : (uint32_t)(rnd() & 7) << 22 | (uint32_t)(rnd() & 1) << 25; for (size_t k = 0; k < SIZE / 8; k++) ((uint64_t *)first)[k] = k & 7 ? k * 0x9e3779b97f4a7c15 : value();
		int st[2]; uint32_t fc[2], fs[2]; uint64_t pc = 0x500000000ull;
		for (int pass = 0; pass < 2; pass++) { out[pass] = in; memcpy((void *)MEM, first, SIZE); sig = trap = 0;
			if (!sigsetjmp(jb, 1)) { a64_fpcr_write(&out[pass], fpcr); a64_fpsr_write(&out[pass], 0); st[pass] = pass ? hao_jit_exec_code(&out[pass], code, n, pc) : interp(&out[pass], code, n, pc); } else st[pass] = -2;
			fc[pass] = a64_fpcr_read(&out[pass]); fs[pass] = a64_fpsr_read(&out[pass]); __asm__ volatile("ldmxcsr %0" : : "m"(mxcsr)); if (!pass) memcpy(after, (void *)MEM, SIZE); }
		insns += n; char why[200] = ""; hao_cpu *a = &out[0], *b = &out[1];
		if (st[0] == -3) { left++; continue; }      /* or went round a loop too often */
		if (st[1] == -2 && trap == 13) { marked++; continue; }      /* a marked address: the fault handler does it (tests/arm_tagged.c) */
		if (st[0] == -2) faults++; else if (st[0] != HAO_EXIT_NONE && st[0] != -3) undef++; else ran++;
		if (st[0] != st[1]) snprintf(why, sizeof why, "ends %d, translated %d (signal %d)", st[0], st[1], sig);
		else if (st[0] == HAO_EXIT_NONE || st[0] == -2) {
			for (int k = 0; k < 32 && !why[0]; k++) if (k != 18 && a->x[k] != b->x[k]) snprintf(why, sizeof why, "x%d %llx, translated %llx", k, a->x[k], b->x[k]);
			if (st[0] != -2) {
				if (!why[0] && hao_nzcv(a) != hao_nzcv(b)) snprintf(why, sizeof why, "nzcv %x, translated %x", hao_nzcv(a), hao_nzcv(b));
				uint64_t *p = (uint64_t *)a->v, *q = (uint64_t *)b->v; for (int k = 0; k < 64 && !why[0]; k++) if (p[k] != q[k]) snprintf(why, sizeof why, "v%d.%d %016llx, translated %016llx", k / 2, k & 1, p[k], q[k]);
				if (!why[0] && fc[0] != fc[1]) snprintf(why, sizeof why, "fpcr %x, translated %x", fc[0], fc[1]);
				if (!why[0] && (fs[0] ^ fs[1]) & 1u << 27) snprintf(why, sizeof why, "saturation flag");
				if (!why[0] && (fs[0] ^ fs[1]) & 0x9f) flags++;
			}
			if (!why[0] && memcmp(after, (void *)MEM, SIZE)) { size_t k = 0; while (after[k] == ((uint8_t *)MEM)[k]) k++; snprintf(why, sizeof why, "memory at %zx", k); }
		}
		if (why[0]) { if (bad++ < 40) { printf("DIFFERENT: %s | fpcr %x |", why, fpcr); for (int k = 0; k < n; k++) printf(" %08x", code[k]); puts(""); } }
	}
	printf("%ld pieces, %ld instructions: %ld ran, %ld ended in a memory fault, %ld unknown instruction, %ld jumped out, %ld marked addresses; %ld DIFFERENT; %ld only in the inexact-type flags\n", want, insns, ran, faults, undef, left, marked, bad, flags);
	return bad != 0; }

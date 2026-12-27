// Code that is written over again and again while it runs, as JavaScript engines do it: cells in several pages, joined by direct branches. The right answer is worked out alongside in C.
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/ucontext.h>
#include <unistd.h>
enum { CELLS = 1500, WORDS = 8, THREADS = 3 };       // 48 KB each thread: 12 pages
typedef struct { uint32_t add, mul; int next, other; } cell;   // x0 = x0 * mul + add; if (x0 & 1) go to other, else to next; -1: return
typedef struct { uint32_t *code; cell c[CELLS]; uint64_t seed; long bad, runs, writes; } job;
static uint64_t rnd(uint64_t *s) { *s ^= *s << 13; *s ^= *s >> 7; *s ^= *s << 17; return *s; }
static int32_t rel(int from, int to) { return to - from; }
static void put(job *j, int k)
{
	cell *c = &j->c[k]; uint32_t w[WORDS]; int at = k * WORDS, ret = CELLS * WORDS;
	w[0] = 0xD1000421;                                              // sub x1, x1, #1
	w[1] = 0xB4000001 | (rel(at + 1, ret) & 0x7ffff) << 5;          // cbz x1, the end
	w[2] = 0xD2800002 | c->mul << 5;                                // mov x2, #mul
	w[3] = 0xD2800003 | c->add << 5;                                // mov x3, #add
	w[4] = 0x9B020C00;                                              // madd x0, x0, x2, x3
	w[5] = 0x37000000 | (rel(at + 5, c->other * WORDS) & 0x3fff) << 5; // tbnz x0, #0, other
	w[6] = 0x14000000 | (rel(at + 6, c->next * WORDS) & 0x3ffffff);  // b next
	w[7] = 0xD4200000;                                              // never reached
	memcpy(j->code + at, w, sizeof w);
}
static void change(job *j, int k) { cell *c = &j->c[k]; c->add = rnd(&j->seed) & 0xffff; c->mul = (rnd(&j->seed) & 0xffff) | 1; c->next = rnd(&j->seed) % CELLS; c->other = rnd(&j->seed) % 4 ? (k + 1 < CELLS ? k + 1 : k - 1) : k / 1000 * 1000 + rnd(&j->seed) % (k / 1000 ? CELLS - 1000 : 1000); }   // tbnz reaches 1023 cells
static void *work(void *p)
{
	job *j = p; pthread_jit_write_protect_np(0);
	for (int k = 0; k < CELLS; k++) { change(j, k); put(j, k); }
	j->code[CELLS * WORDS] = 0xD65F03C0;                              // ret
	sys_icache_invalidate(j->code, (CELLS * WORDS + 1) * 4);
	for (int r = 0; r < 4000; r++) {
		int start = rnd(&j->seed) % CELLS; uint64_t x = rnd(&j->seed), n = 2 + rnd(&j->seed) % 3000, want = x; int k = start;
		for (uint64_t m = n; --m; k = want & 1 ? j->c[k].other : j->c[k].next) want = want * j->c[k].mul + j->c[k].add;
		pthread_jit_write_protect_np(1);
		uint64_t got = ((uint64_t (*)(uint64_t, uint64_t))(j->code + start * WORDS))(x, n);
		pthread_jit_write_protect_np(0);
		j->bad += got != want; j->runs++;
		int many = r % 50 ? 1 + rnd(&j->seed) % 6 : 200;
		for (int m = 0; m < many; m++) {
			int q = rnd(&j->seed) % CELLS; change(j, q); put(j, q); j->writes++;
			if (rnd(&j->seed) & 1) sys_icache_invalidate(j->code + q * WORDS, WORDS * 4); else sys_icache_invalidate(j->code + q * WORDS + 2, (WORDS - 2) * 4);  // also only the part that is different
		}
	}
	return 0;
}
static uint32_t *f; static volatile int hit, wrong, ticks, outside; static volatile uint64_t x5;
static void fault(int s, siginfo_t *i, void *u)
{
	ucontext_t *c = u; uint64_t pc = c->uc_mcontext->__ss.__pc; hit++; x5 = c->uc_mcontext->__ss.__x[5];
	if (pc != (uint64_t)(f + 3)) wrong++;
	c->uc_mcontext->__ss.__x[4] = 77; c->uc_mcontext->__ss.__pc = pc + 4;             // as WebAssembly's handler: go on behind it
}
static uint32_t *lo, *hi;
static void tick(int s, siginfo_t *i, void *u) { uint64_t pc = ((ucontext_t *)u)->uc_mcontext->__ss.__pc; ticks++; if (pc < (uint64_t)lo || pc >= (uint64_t)hi) outside++; }
int main(void)
{
	pthread_t t[THREADS]; job *j = calloc(THREADS, sizeof *j); int bad = 0;
	for (int k = 0; k < THREADS; k++) { j[k].seed = 88172645463325252ull + k * 977; j[k].code = mmap(0, 65536, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE | MAP_JIT, -1, 0); if (j[k].code == MAP_FAILED) { puts("no memory for code"); return 2; } pthread_create(&t[k], 0, work, &j[k]); }
	for (int k = 0; k < THREADS; k++) { pthread_join(t[k], 0); printf("thread %d: %ld runs, %ld cells written over, %ld wrong\n", k, j[k].runs, j[k].writes, j[k].bad); bad |= j[k].bad != 0; }
	// a fault in the third instruction after a joined branch
	f = mmap(0, 16384, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE | MAP_JIT, -1, 0); pthread_jit_write_protect_np(0);
	uint32_t w[] = { 0x14000001, 0x91000405, 0x910004A5, 0xF9400024, 0x8B050080, 0xD65F03C0 };   // b .+4; add x5,x0,#1; add x5,x5,#1; ldr x4,[x1]; add x0,x4,x5; ret
	memcpy(f, w, sizeof w); sys_icache_invalidate(f, sizeof w); pthread_jit_write_protect_np(1);
	void *no = mmap(0, 16384, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
	struct sigaction a = { .sa_sigaction = fault, .sa_flags = SA_SIGINFO }; sigaction(SIGSEGV, &a, 0); sigaction(SIGBUS, &a, 0);
	int sum = 0; for (int k = 0; k < 50; k++) sum += ((uint64_t (*)(uint64_t, void *))f)(k, no) == 77 + k + 2 && x5 == k + 2;
	printf("faults: %d, at the wrong place: %d, went on rightly: %d of 50\n", hit, wrong, sum); bad |= hit != 50 || wrong || sum != 50;
	// signals from outside during a joined loop: is the reported place in the loop?
	uint32_t *g = f + 1024; pthread_jit_write_protect_np(0); for (int k = 0; k < 64; k++) { g[k * 2] = 0x91000400; g[k * 2 + 1] = 0x14000001; }   // add x0,x0,#1; b next
	g[128] = 0xEB01001F; g[129] = 0x54000003 | (-129 & 0x7ffff) << 5; g[130] = 0xD65F03C0; sys_icache_invalidate(g, 131 * 4); pthread_jit_write_protect_np(1);   // cmp x0,x1; b.lo start; ret
	lo = g; hi = g + 131; struct sigaction b = { .sa_sigaction = tick, .sa_flags = SA_SIGINFO | SA_RESTART }; sigaction(SIGALRM, &b, 0);
	uint64_t end = 0; struct itimerval v = { { 0, 2000 }, { 0, 2000 } }; 
	setitimer(ITIMER_REAL, &v, 0); for (int k = 0; k < 40; k++) end += ((uint64_t (*)(uint64_t, uint64_t))g)(0, 6400000) == 6400000; v.it_value.tv_usec = v.it_interval.tv_usec = 0; setitimer(ITIMER_REAL, &v, 0);
	fprintf(stderr, "signals %d, reported outside the loop %d\n", ticks, outside);
	printf("loops right: %llu of 40, signals came: %d, place mostly right: %d\n", end, ticks > 5, outside * 10 <= ticks); bad |= end != 40;
	puts(bad ? "FAILED" : "all right"); return bad;
}

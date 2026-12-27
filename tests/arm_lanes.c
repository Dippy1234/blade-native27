/* Every instruction of hao/lanes.inc on random and extreme values: prints a sum over all results, the FPSR and the
 * condition flags. The same program with HAO_INTERP=1 (the exact mode) must print the same. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
struct s { uint64_t v[12][2]; uint64_t x[6], fpsr, nzcv; uint8_t mem[64]; };
#define ONE(k, text) __attribute__((noinline)) static void f##k(struct s *p) { __asm__ volatile( \
    "msr fpsr, xzr\n ldp q0, q1, [%0]\n ldp q2, q3, [%0, #32]\n ldp q4, q5, [%0, #64]\n ldp q6, q7, [%0, #96]\n" \
    "ldp q16, q17, [%0, #128]\n ldp q18, q19, [%0, #160]\n ldp x9, x10, [%0, #192]\n ldp x11, x14, [%0, #208]\n" \
    "add x12, %0, #256\n add x13, %0, #272\n ldr x15, [%0, #232]\n msr nzcv, x15\n" text "\n mrs x15, nzcv\n str x15, [%0, #232]\n" \
    "mrs x15, fpsr\n str x15, [%0, #224]\n sub x12, x12, %0\n sub x13, x13, %0\n str q0, [%0]\n stp q16, q17, [%0, #128]\n stp q18, q19, [%0, #160]\n" \
    "str x11, [%0, #208]\n stp x12, x13, [%0, #240]\n" \
    :: "r"(p) : "v0","v1","v2","v3","v4","v5","v6","v7","v16","v17","v18","v19","x9","x10","x11","x12","x13","x14","x15","cc","memory"); }
#include "arm_lanes.h"
#undef ONE
#define ONE(k, text) { text, f##k },
static const struct { const char *name; void (*f)(struct s *); } all[] = {
#include "arm_lanes.h"
};
static uint64_t seed = 88172645463325252ull;
static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed * 0x2545F4914F6CDD1Dull; }
static const uint64_t special[] = {0, 0x8000000000000000ull, 0x3ff0000000000000ull, 0xbff0000000000000ull, 0x7ff0000000000000ull, 0xfff0000000000000ull,
    0x7ff8000000000001ull, 0x7ff0000000000001ull, 1, 0x000fffffffffffffull, 0x0010000000000000ull, 0x7fefffffffffffffull, 0x3f8000003f800000ull,
    0x7f8000007f800001ull, 0x0000000100800000ull, 0x8000000080000000ull, 0x7fffffff7fffffffull, 0x7fff80007fff8000ull, 0xffffffffffffffffull, 0x00ff80017f80fe01ull};
#define PICK (special[rnd() % (sizeof special / 8)])
static uint64_t any(void) { switch (rnd() % 4) { case 0: return PICK; case 1: return (PICK & 0xffffffffull) | rnd() << 32; default: return rnd(); } }
static uint64_t dbl(void) { if (rnd() % 4 == 0) return PICK; union { double d; uint64_t u; } u; u.d = (double)(int64_t)rnd() / (double)(1ull << (rnd() % 63)); return u.u; }
static uint64_t sgl(void) { if (rnd() % 4 == 0) return PICK; union { float f[2]; uint64_t u; } u; for (int k = 0; k < 2; k++) u.f[k] = (float)(int64_t)rnd() / (float)(1ull << (rnd() % 63)); return u.u; }
int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 3000, timing = argc > 2;
    for (int k = 0; k < COUNT; k++) {
        uint64_t h = 1469598103934665603ull;
        struct s a;
        double t0 = 0;
        for (int i = 0; i < n; i++) {
            if (!timing || !i) {
                for (int r = 0; r < 12; r++) for (int q = 0; q < 2; q++) a.v[r][q] = r == 3 ? rnd() & (rnd() % 3 ? 0x1f1f1f1f1f1f1f1full : ~0ull) : r == 4 || r == 5 ? dbl() : r == 6 || r == 7 ? sgl() : any();
                if (!timing && rnd() % 3 == 0) for (int q = 0; q < 2; q++) a.v[3][q] = 0ull - (a.v[3][q] & 0x3f3f3f3f3f3f3f3full);
                if (rnd() % 8 == 0) { a.v[5][0] = a.v[4][0] ^ (rnd() & 1) << 63; a.v[7][0] = a.v[6][0]; }
                for (int q = 0; q < 6; q++) a.x[q] = any();
                a.fpsr = 0; a.nzcv = rnd() & 0xf0000000u;
                for (int q = 0; q < 64; q++) a.mem[q] = (uint8_t)rnd();
                if (timing) { a.v[4][0] = a.v[4][1] = 0x4002000000000000ull; a.v[5][0] = a.v[5][1] = 0x4012000000000000ull; a.v[6][0] = a.v[6][1] = 0x4012000040120000ull; a.v[7][0] = a.v[7][1] = 0x4002000040320000ull;
                              for (int q = 0; q < 6; q++) a.x[q] &= 0x0fffffff0fffffffull; for (int q = 0; q < 2; q++) a.v[1][q] &= 0x0fffffff0fffffffull; t0 = (double)clock(); }
            }
            all[k].f(&a);
            if (!timing) for (const uint64_t *p = (const uint64_t *)&a; p < (const uint64_t *)(&a + 1); p++) h = (h ^ *p) * 1099511628211ull;
        }
        if (timing) printf("%6.1f ns  %s\n", ((double)clock() - t0) * 1000 / n, all[k].name);
        else printf("%016llx %s\n", (unsigned long long)h, all[k].name);
    }
    return 0;
}

/* nanoseconds per instruction, 32 of a kind in a row */
#include <stdio.h>
#include <stdint.h>
#include <time.h>
static uint64_t now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static uint8_t mem[256] __attribute__((aligned(16)));
#define T(text) { double best = 1e9; for (int r = 0; r < 5; r++) { uint64_t t = now(); \
    __asm__ volatile("mov x12, %0\n mov x10, #12345\n mov w9, #77\n movi v1.16b, #3\n movi v2.8h, #5\n movi v3.16b, #1\n fmov v4.2d, #1.5\n fmov v5.2d, #2.5\n fmov v6.4s, #1.5\n fmov v7.4s, #2.5\n movi v0.2d, #0\n" \
    "mov x11, #20000\n 1:\n .rept 32\n " text "\n .endr\n subs x11, x11, #1\n b.ne 1b\n" :: "r"(mem) : "x9","x10","x11","x12","v0","v1","v2","v3","v4","v5","v6","v7","v16","v17","v18","v19","cc","memory"); \
    double d = (double)(now() - t) / (20000.0 * 32); if (d < best) best = d; } printf("%6.2f  %s\n", best, text); }
int main(void) {
    T("smlal v0.4s, v1.4h, v2.h[3]") T("umull2 v0.4s, v1.8h, v2.h[3]") T("umaxp v0.4s, v1.4s, v2.4s") T("ushl v0.8h, v1.8h, v3.8h") T("sshl v0.16b, v1.16b, v3.16b")
    T("srshl v0.4s, v1.4s, v3.4s") T("fmin v0.2d, v4.2d, v5.2d") T("facgt v0.4s, v6.4s, v7.4s") T("fnmul d0, d4, d5") T("ucvtf d0, w9, #16") T("scvtf v0.4s, v1.4s, #8")
    T("crc32x w9, w9, x10") T("crc32b w9, w9, w10") T("ld4 {v16.b, v17.b, v18.b, v19.b}[5], [x12]") T("st2 {v1.h, v2.h}[2], [x12]") T("ld3r {v16.4s, v17.4s, v18.4s}, [x12]")
    T("fmul d0, d4, d5") T("fadd v0.4s, v6.4s, v7.4s") T("fmadd d0, d4, d5, d4") T("fadd d0, d4, d5") return 0; }

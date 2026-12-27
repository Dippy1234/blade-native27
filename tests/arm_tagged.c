// ARM Macs ignore the top byte of an address: load and store through marked pointers in every common way, and time it.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <time.h>
#include <arm_neon.h>
#define T(p, t) ((void *)((uintptr_t)(p) | (uint64_t)(t) << 56))
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int c, char **v) {
	static _Alignas(64) uint64_t a[64]; int bad = 0; for (int i = 0; i < 64; i++) a[i] = i * 0x0101010101010101ull;
	static const uint8_t tags[] = {1, 0x12, 0x7f, 0x80, 0xa5, 0xff};
	for (int k = 0; k < 6; k++) { volatile uint64_t *p = T(a, tags[k]); int n = 0;
		if (p[3] != a[3]) bad++, n |= 1; p[5] = 77; if (a[5] != 77) bad++, n |= 2; if (((volatile uint8_t *)p)[9] != 1) bad++, n |= 4;
		uint64_t x, y; __asm__ volatile("ldp %0, %1, [%2, #16]" : "=r"(x), "=r"(y) : "r"(p)); if (x != a[2] || y != a[3]) bad++, n |= 8;
		if (atomic_fetch_add((_Atomic uint64_t *)&p[6], 1) != a[6] - 1) bad++, n |= 16; uint64x2_t q = vld1q_u64((void *)&p[8]); if (vgetq_lane_u64(q, 1) != a[9]) bad++, n |= 32;
		uint64_t e; do { __asm__ volatile("ldaxr %0, [%1]" : "=r"(e) : "r"(p + 7)); __asm__ volatile("stlxr %w0, %1, [%2]" : "=&r"(y) : "r"(e + 1), "r"(p + 7)); } while ((uint32_t)y); if (a[7] != e + 1) bad++, n |= 64;
		uint64_t i = (uint64_t)tags[k] << 56 | 32; __asm__ volatile("ldr %0, [%1, %2]" : "=r"(x) : "r"(a), "r"(i)); if (x != a[4]) bad++, n |= 128;
		printf("mark %02x: %s %x\n", tags[k], n ? "WRONG" : "right", n); }
	printf(bad ? "%d WRONG\n" : "all right\n", bad); fflush(stdout);
	double t = now(); volatile uint64_t *p = T(a, 0x12); uint64_t s = 0; for (int i = 0; i < 100000; i++) s += p[i & 63]; printf("%.1f ns a marked load\n", (now() - t) / 100000 * 1e9);
	return bad != 0; }

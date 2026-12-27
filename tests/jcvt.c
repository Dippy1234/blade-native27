// FJCVTZS on many numbers against a plain integer calculation written here (ARM's rules: FPToFixedJS), result, NZCV and the sticky exception flags; then its speed.
#include <mach/mach_time.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint64_t rng = 88172645463325252ull; static uint64_t next(void) { rng ^= rng << 13; rng ^= rng >> 7; return rng ^= rng << 17; }
static void want(uint64_t b, uint32_t *r, unsigned *z, unsigned *f) {
	int s = b >> 63, e = b >> 52 & 0x7ff; uint64_t m = b & ((1ull << 52) - 1); *r = 0; *z = 0; *f = 0;
	if (e == 0x7ff) { *f = 1; return; } if (!e && !m) { *z = !s; return; } if (e) m |= 1ull << 52; else e = 1; e -= 1075;
	int frac = 0; uint64_t n; int big = 0; if (e >= 0) { n = e < 64 ? m << e : 0; big = 1; if (e < 11 && !(m << e >> 31)) big = 0; } else if (-e >= 64) { n = 0; frac = 1; } else { n = m >> -e; frac = (m & ((1ull << -e) - 1)) != 0; }
	if (e < 0) big = n > (s ? 0x80000000ull : 0x7fffffffull); *r = (uint32_t)(s ? -n : n); *f = big ? 1 : frac ? 16 : 0; *z = !big && !frac; }
__attribute__((noinline)) static void ask(double d, uint32_t *r, uint64_t *nzcv, uint64_t *fpsr) { uint64_t w, n, f; __asm__ volatile("msr fpsr, xzr\n fjcvtzs %w0, %d3\n mrs %1, nzcv\n mrs %2, fpsr" : "=&r"(w), "=&r"(n), "=&r"(f) : "w"(d) : "cc"); *r = w; *nzcv = n; *fpsr = f; }
int main(void) {
	static const double special[] = {0, -0.0, 1, -1, 0.5, -0.5, 2147483647, 2147483648, 2147483647.5, -2147483648, -2147483648.5, -2147483649, 4294967295, 4294967296, 4294967297.75, 6442450944, 1e10, -1e10, 9007199254740993, 9223372036854775808.0, 1.8446744073709552e19, 3.9614081257132169e28, 7.9e28, 1e300, -1e300, INFINITY, -INFINITY, NAN, 4.9e-324, 2.2250738585072014e-308};
	long bad = 0, n = 0; for (long i = 0; i < 3000000; i++) { double d; uint64_t b;
		if (i < (long)(sizeof special / 8)) d = special[i]; else switch (i & 7) { case 0: b = next(); memcpy(&d, &b, 8); break; case 1: d = (double)(int64_t)(next() >> (next() & 63)); break; case 2: d = -(double)(int64_t)(next() >> (next() & 63)); break; case 3: d = (double)(int32_t)next() + 0.25; break; case 4: d = -2147483648.0 - (double)(next() & 7) / 4; break; case 5: d = ldexp((double)(next() >> 11), (int)(next() % 110) - 60); break; case 6: d = -ldexp((double)(next() >> 11), (int)(next() % 110) - 60); break; default: d = (double)(int32_t)next(); }
		memcpy(&b, &d, 8); uint32_t r, w; uint64_t nz, fs; unsigned z, f; ask(d, &r, &nz, &fs); want(b, &w, &z, &f); n++;
		if (r != w || nz != (uint64_t)z << 30 || (fs & 0x9f) != f) if (bad++ < 5) printf("%a: got %x %llx %llx, wanted %x %x %x\n", d, r, nz, fs & 0x9f, w, z << 30, f); }
	printf("%ld numbers, %ld wrong\n", n, bad);
	mach_timebase_info_data_t tb; mach_timebase_info(&tb); uint64_t t0 = mach_absolute_time(); int32_t x = 0; for (int i = 0; i < 20000000; i++) { double d = (double)x * 31 + i; __asm__ volatile("fjcvtzs %w0, %d1" : "=r"(x) : "w"(d) : "cc"); }
	fprintf(stderr, "%.1f ns each\n", (double)(mach_absolute_time() - t0) * tb.numer / tb.denom / 2e7); return bad != 0; }

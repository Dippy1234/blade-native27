#include <stdio.h>
#include "../battery/kext/fan_policy.h"
static FanPolicy p = { kFanNormal, 0, 0, 0, 0 };
static uint32_t run(uint32_t degrees, int ticks) { uint32_t m = 0; while (ticks--) m = fanStep(p, degrees); return m; }
int main() {
	printf("%u %u %u %u\n", fanDegrees(60ull << 16 | 0x88000000, 100u << 16), fanDegrees(0, 100u << 16), fanDegrees(0, 0), fanDegrees(120ull << 16, 100u << 16));
	printf("%u ", run(45, 20));     // cool: normal
	printf("%u ", run(88, 1));      // hot for one reading: the mean is 55
	printf("%u ", run(88, 1));      // 63: not yet
	printf("%u ", run(88, 1));      // 70
	printf("%u ", run(88, 3));      // 74, 78, 80: the strongest
	printf("%u ", run(70, 60));     // between: it stays
	printf("%u ", run(55, 5));      // cool, but not for half a minute
	printf("%u ", run(55, 10));     // one step down
	printf("%u ", run(55, 60));     // below the limit for more air: normal, a minute later
	printf("%u ", run(42, 30));     // normal again
	printf("%u ", run(91, 1));      // very hot for a moment, as at a login: more air
	printf("%u ", run(70, 2));      // and it was only a moment
	printf("%u ", run(91, 2));      // twice in a row: the strongest
	p = { kFanNormal, 0, 0, 0, 0 };
	run(50, 5);
	printf("%u ", run(97, 1));      // near the limit: at once
	p = { kFanNormal, 0, 0, 0, 0 };
	printf("%u ", run(82, 1));      // a start: one reading is not enough
	printf("%u ", run(82, 1));      // two are
	p = { kFanNormal, 0, 0, 0, 0 };
	printf("%u ", run(74, 5));      // warm for less than half a minute
	printf("%u ", run(74, 1));      // for half a minute
	p = { kFanNormal, 0, 0, 0, 0 };
	printf("%u ", run(0, 1));       // no temperature: more air
	run(95, 10);
	printf("%u\n", run(0, 1));      // and never less
	// lit; closed and cool; it stays quiet at 57; a mean of 58; not again at 50; no temperature; again at 49 though the mean is 55; one hot reading; the mean still warm
	printf("%d %d %d %d %d %d %d %d %d\n", fanQuiet(false, false, 40, 400), fanQuiet(false, true, 42, 420), fanQuiet(true, true, 57, 570), fanQuiet(true, true, 56, 580), fanQuiet(false, true, 50, 500),
	    fanQuiet(true, true, 0, 0), fanQuiet(false, true, 49, 550), fanQuiet(true, true, 75, 480), fanQuiet(false, true, 45, 590));
}

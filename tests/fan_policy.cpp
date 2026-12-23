#include <stdio.h>
#include "../battery/kext/fan_policy.h"
static FanPolicy p = { kFanNormal, 0, 0 };
static uint32_t run(uint32_t degrees, int ticks) { uint32_t m = 0; while (ticks--) m = fanStep(p, degrees); return m; }
int main() {
	printf("%u %u %u %u\n", fanDegrees(60ull << 16 | 0x88000000, 100u << 16), fanDegrees(0, 100u << 16), fanDegrees(0, 0), fanDegrees(120ull << 16, 100u << 16));
	printf("%u ", run(45, 20));     // cool: normal
	printf("%u ", run(95, 1));      // hot at once: the smoothed value is 57
	printf("%u ", run(95, 1));      // 67
	printf("%u ", run(95, 1));      // 74
	printf("%u ", run(66, 60));     // between: it stays
	printf("%u ", run(55, 6));      // cool, but not for a minute
	printf("%u ", run(55, 14));     // one step down
	printf("%u ", run(55, 60));     // between: it stays
	printf("%u ", run(42, 24));     // normal again
	printf("%u ", run(0, 1));       // no temperature: more air
	run(95, 10);
	printf("%u\n", run(0, 1));      // and never less
}

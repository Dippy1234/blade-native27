// rootprobe/rest_why.h on pretend settings, and metal/kext/dark_pace.h.
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "../rootprobe/rest_why.h"
#include "../metal/kext/dark_pace.h"
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static uint32_t space[64], more[16]; static int reads;
static uint32_t at(uint32_t place, uint32_t offset) { reads++; return place == 0x1000 ? offset < 0x100 ? space[offset / 4] : offset < 0x140 ? more[(offset - 0x100) / 4] : 0xffffffff : 0xffffffff; }
int main(void)
{
	uint32_t o[7];
	CHECK(!rest_device(0x2000, at, o));
	space[0] = 0x501515b7; space[1] = 1u << 20; space[0x34 / 4] = 0x80; space[0x80 / 4] = 0x9001; space[0x84 / 4] = 0x8; space[0x90 / 4] = 0x10; space[0xa0 / 4] = 0x10430142;
	CHECK(rest_device(0x1000, at, o) && o[0] == 0x1000 && o[1] == 0x501515b7 && o[2] == 0x10430142 && o[3] == 8);
	CHECK(o[4] == 0xffffffff && o[6] == 0xffffffff);
	more[0] = 0x11010018; more[1] = 0x10031003; more[4] = 0x0001001e; more[5] = 0x1f; more[6] = 0xf;
	CHECK(rest_device(0x1000, at, o) && o[4] == 0x1f && o[5] == 0xf && o[6] == 0x10031003);
	more[4] = 0x1001001e; reads = 0; CHECK(rest_device(0x1000, at, o) && reads < 400);
	CHECK((TOUCH_WAITS >> 4 & 7) == 4 && (TOUCH_WAITS >> 7 & 0x3ff) == 95 && (TOUCH_WAITS >> 17 & 7) == 2 && (TOUCH_WAITS >> 20 & 0x3ff) == 48 && !(TOUCH_WAITS >> 30) && !(TOUCH_WAITS & 2));
	{ volatile uint32_t w = 0; rest_touch(&w, 1); CHECK(w == TOUCH_WAITS); }                   // no answer about its state: not switched
	space[0x90 / 4] = 0x8010; reads = 0; CHECK(rest_device(0x1000, at, o) && reads < 400);     // a list that leads back to itself ends
	space[1] = 0; CHECK(rest_device(0x1000, at, o) && o[2] == 0xffffffff && o[3] == 0xffffffff);
	for (int i = 0; i < REST_WORDS; i++) CHECK(rest_words[i] < 0x2000 && !(rest_words[i] & 3) && rest_words[i]);
	CHECK(bladeDarkWait(0, 0, false, false) == 0 && bladeDarkWait(500, 0, true, false) == 0 && bladeDarkWait(500, 0, false, true) == 0);
	CHECK(bladeDarkWait(500, 0, false, false) == 20 && bladeDarkWait(500, 493, false, false) == 7 && bladeDarkWait(500, 500, false, false) == 0);
	puts("right"); return 0;
}

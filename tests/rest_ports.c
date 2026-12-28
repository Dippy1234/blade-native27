// rootprobe/rest_ports.h on a pretend chip.
#include <stdio.h>
#include <string.h>
#include "../rootprobe/rest_ports.h"
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static uint32_t space[4][64], usb[1024]; static int forgets, stuck, waited, early, order[16], orders;
static int which(uint32_t p) { for (int i = 0; i < 4; i++) if (rest_ports[i].place == p) return i; return -1; }
static uint32_t at(uint32_t p, uint32_t o) { int i = which(p); return i < 0 ? 0xffffffff : space[i][o / 4]; }
static void set(uint32_t p, uint32_t o, uint32_t v)
{
	int i = which(p);
	if (o == 0x84) {
		if (stuck) return;
		if ((space[i][33] & 3) == 3 && !(v & 3)) { early = waited; if (forgets) { space[i][1] = 0x100000; space[i][4] = 0; if (i == 3) usb[32 + 12] = 0; } }
		order[orders++] = i * 10 + (v & 3);
	}
	space[i][o / 4] = o == 4 ? (space[i][1] & 0xffff0000) | (v & 0xffff) : v;
}
static volatile uint32_t *regs(void) { return (space[3][33] & 3) ? 0 : usb; }
static void wait(uint32_t ms) { waited += (int)ms; if (usb[32] & 1) usb[33] &= ~1u; else usb[33] |= 1; }
static const struct rest_ports_io io = { at, set, regs, wait };
static void fresh(struct rest_ports_state *s)
{
	memset(space, 0, sizeof space); memset(usb, 0, sizeof usb); memset(s, 0, sizeof *s); forgets = stuck = waited = orders = 0;
	for (int i = 0; i < 4; i++) { space[i][0] = rest_ports[i].number; space[i][1] = 0x00100006; space[i][4] = 0x1000 * (i + 1); space[i][13] = 0x80; space[i][32] = 0x9001; space[i][33] = 0x8108; space[i][36] = 0x10; }
	usb[0] = 0x01200080; usb[1] = 5u << 24; usb[32] = 5; usb[33] = 0; usb[32 + 12] = 0x7000; usb[32 + 14] = 64;
}
int main(void)
{
	struct rest_ports_state s;
	fresh(&s); rest_ports_down(&s, &io, 7); for (int i = 0; i < 3; i++) CHECK(s.says[i] == PORT_RESTS && (space[i][33] & 3) == 3 && !(space[i][33] & 0x8000));
	CHECK(s.says[3] == PORT_LEFT && !(space[3][33] & 3) && (usb[32] & 1));
	rest_ports_down(&s, &io, 15); CHECK(s.says[3] == PORT_RESTS && !(usb[32] & 1) && order[3] == 33 && orders == 4);
	waited = 0; rest_ports_up(&s, &io); for (int i = 0; i < 4; i++) CHECK(s.says[i] == PORT_BACK && !(space[i][33] & 3) && space[i][4] == 0x1000u * (i + 1));
	CHECK((usb[32] & 1) && !(usb[33] & 1) && waited >= 11); waited = 0; rest_ports_up(&s, &io); CHECK(!waited);
	rest_ports_down(&s, &io, 15); CHECK(s.says[3] == PORT_RESTS); rest_ports_up(&s, &io); CHECK(s.says[3] == PORT_BACK);     // and again
	fresh(&s); usb[32 + 0x100 + 8] = 1; space[0][40] = 1u << 29; space[1][42] = 1u << 22; rest_ports_down(&s, &io, 15);     // plugged in: left alone
	CHECK(s.says[0] == PORT_BUSY && s.says[1] == PORT_BUSY && s.says[2] == PORT_RESTS && s.says[3] == PORT_BUSY && (usb[32] & 1));
	fresh(&s); space[3][33] = 0; space[2][0] = 0xffffffff; space[0][33] = 0; rest_ports_down(&s, &io, 15); CHECK(s.says[0] == PORT_RESTS && s.says[3] == PORT_FORGETS && s.says[2] == PORT_ABSENT && (usb[32] & 1));
	fresh(&s); usb[32] = 0; usb[33] = 1; rest_ports_down(&s, &io, 8); CHECK(s.says[3] == PORT_NO_STOP && !orders);
	fresh(&s); stuck = 1; rest_ports_down(&s, &io, 8); CHECK(s.says[3] == PORT_REFUSED && (usb[32] & 1));
	fresh(&s); rest_ports_down(&s, &io, 15); forgets = 1; rest_ports_up(&s, &io);       // power was cut: settings given back, the USB controller is honestly lost
	CHECK(s.says[0] == PORT_BACK && space[0][4] == 0x1000 && (space[0][1] & 0xffff) == 6 && s.says[3] == PORT_LOST && space[3][4] == 0x4000);
	fresh(&s); space[0][33] = 0x100; space[0][38] = 0x00100027; space[0][42] = 0x00401028; space[0][42] &= ~(1u << 22); space[0][40] = 0x10110040; space[0][7] = 0x200030f0; space[0][60] = 0xabc;    // a port that forgets
	rest_ports_down(&s, &io, 1); CHECK(s.says[0] == PORT_RESTS);
	space[0][38] = 0; space[0][42] = 0x00080000; space[0][40] = 0x10110000; space[0][7] = 0; space[0][60] = 0; space[0][4] = 0; space[0][1] = 0x100000; rest_ports_up(&s, &io);
	CHECK(s.says[0] == PORT_BACK && space[0][38] == 0x27 && space[0][42] == 0x1028 && space[0][40] == 0x40 && space[0][7] == 0x30f0 && space[0][60] == 0xabc && space[0][4] == 0x1000 && (space[0][1] & 0xffff) == 6 && s.given[0] == 7);
	puts("right"); return 0;
}

// The USB-C part of the chip (two Thunderbolt ports, the Thunderbolt controller, its USB controller) into its rest and back, only while nothing is
// plugged in: awake it keeps the whole chip out of C10 (trial, 28 December 2026). PCI power management and xHCI 1.2 by their specifications; the order as
// Linux does it before a sleep: what hangs on a port first, the USB controller stopped before. `set` writes 4 bytes. Shared with tests/rest_ports.c.
#pragma once
#include <stdint.h>

enum { PORTS_ALL = 4, PORTS_USB = 3, PORTS_WORDS = 64 };
struct rest_port { uint32_t place, number; };
static const struct rest_port rest_ports[PORTS_ALL] = { {0x38000, 0x9a238086}, {0x39000, 0x9a258086}, {0x6a000, 0x9a1b8086}, {0x68000, 0x9a138086} };
enum rest_port_says { PORT_LEFT = 0, PORT_RESTS = 1, PORT_BACK = 2, PORT_ABSENT = 3, PORT_BUSY = 4, PORT_FORGETS = 5, PORT_NO_STOP = 6, PORT_LOST = 7, PORT_REFUSED = 8 };
struct rest_ports_state { uint32_t says[PORTS_ALL], power[PORTS_ALL], given[PORTS_ALL], kept[PORTS_ALL][PORTS_WORDS], usb_config, usb_table[2]; };
struct rest_ports_io {
	uint32_t (*at)(uint32_t place, uint32_t offset);
	void (*set)(uint32_t place, uint32_t offset, uint32_t value);
	volatile uint32_t *(*usb)(void);        // the USB controller's registers (4096 bytes), or none
	void (*wait)(uint32_t milliseconds);
};

static inline uint32_t
rest_ports_cap(const struct rest_ports_io *io, uint32_t place, uint32_t kind)
{
	uint32_t next = io->at(place, 4) >> 20 & 1 ? io->at(place, 0x34) & 0xfc : 0;
	for (int i = 0; i < 48 && next >= 0x40; i++) {
		const uint32_t head = io->at(place, next);
		if ((head & 0xff) == kind) {
			return next;
		}
		next = head >> 8 & 0xfc;
	}
	return 0;
}
static inline int
rest_ports_usb_empty(volatile uint32_t *r)
{
	const uint32_t op = (r[0] & 0xff) / 4, ports = r[1] >> 24;
	if (r[0] == 0xffffffff || op < 8 || !ports || op * 4 + 0x400 + ports * 16 > 4096) {
		return 0;
	}
	for (uint32_t i = 0; i < ports; i++) {
		if (r[op + 0x100 + i * 4] & 1) {
			return 0;
		}
	}
	return 1;
}
static inline void
rest_ports_down(struct rest_ports_state *s, const struct rest_ports_io *io, uint32_t which)     // which: a bit for each of rest_ports
{
	for (uint32_t i = 0; i < PORTS_ALL; i++) {
		const uint32_t place = rest_ports[i].place;
		if (!(which >> i & 1) || s->says[i] == PORT_RESTS) {
			continue;
		}
		if (io->at(place, 0) != rest_ports[i].number) {
			s->says[i] = PORT_ABSENT;
			continue;
		}
		const uint32_t cap = rest_ports_cap(io, place, 1), link = i < 2 ? rest_ports_cap(io, place, 0x10) : 0;
		const uint32_t power = cap ? io->at(place, cap + 4) : 0;
		// Bit 3: it keeps its settings over the rest. The two ports do not; with nothing behind them all of theirs are given back, as Linux does.
		if (!cap || (i >= 2 && !(power & 8)) || (power & 3)) {
			s->says[i] = PORT_FORGETS;
			continue;
		}
		// a port: no card behind it (link status 29, slot status 22) and no link
		if (i < 2 && (!link || (io->at(place, link + 0x10) >> 29 & 1) || (io->at(place, link + 0x18) >> 22 & 1))) {
			s->says[i] = PORT_BUSY;
			continue;
		}
		if (i == PORTS_USB) {
			volatile uint32_t *const r = io->usb();
			if (!r || !rest_ports_usb_empty(r)) {
				s->says[i] = PORT_BUSY;
				continue;
			}
			volatile uint32_t *const op = r + (r[0] & 0xff) / 4;
			s->usb_config = op[14];
			s->usb_table[0] = op[12];
			s->usb_table[1] = op[13];
			if (!(op[0] & 1) || (op[1] & (1 | 1 << 11 | 1 << 12))) {        // not running as it should: not ours to touch
				s->says[i] = PORT_NO_STOP;
				continue;
			}
			op[0] = op[0] & ~1u;
			for (int k = 0; k < 20 && !(op[1] & 1); k++) {
				io->wait(1);
			}
			if (!(op[1] & 1)) {
				op[0] = op[0] | 1;
				s->says[i] = PORT_NO_STOP;
				continue;
			}
		}
		for (uint32_t k = 0; k < PORTS_WORDS; k++) {
			s->kept[i][k] = io->at(place, k * 4);
		}
		s->power[i] = power;
		io->set(place, cap + 4, (power & ~0x8003u) | 3);        // bit 15 would be cleared by writing it
		io->wait(10);
		s->says[i] = (io->at(place, cap + 4) & 3) == 3 ? PORT_RESTS : PORT_REFUSED;
		if (s->says[i] == PORT_REFUSED && i == PORTS_USB) {
			volatile uint32_t *const r = io->usb();
			r[(r[0] & 0xff) / 4] |= 1;
		}
	}
}
static inline int
power_keeps(const struct rest_ports_state *s, uint32_t i)
{
	return s->power[i] >> 3 & 1;
}
static inline void
rest_ports_up(struct rest_ports_state *s, const struct rest_ports_io *io)
{
	uint32_t any = 0;
	for (uint32_t i = 0; i < PORTS_ALL; i++) {
		if (s->says[i] == PORT_RESTS) {
			const uint32_t cap = rest_ports_cap(io, rest_ports[i].place, 1);
			if (cap) {
				io->set(rest_ports[i].place, cap + 4, s->power[i] & ~0x8003u);
			}
			any = 1;
		}
	}
	if (!any) {
		return;
	}
	io->wait(11);                                   // PCI: 10 ms from D3 to the first use
	for (uint32_t i = PORTS_ALL; i-- > 0;) {
		const uint32_t place = rest_ports[i].place;
		if (s->says[i] != PORT_RESTS) {
			continue;
		}
		const uint32_t cap = rest_ports_cap(io, place, 1);
		s->says[i] = PORT_LOST;
		if (io->at(place, 0) != rest_ports[i].number || !cap || (io->at(place, cap + 4) & 3)) {
			continue;
		}
		// Addresses before the switch (word 1). Status is cleared by writing ones: 0 there (word 1, 7 and the port's own device, link, slot and root status).
		const uint32_t link = i < 2 ? rest_ports_cap(io, place, 0x10) / 4 : 0;
		s->given[i] = 0;
		for (uint32_t k = (power_keeps(s, i) ? 16 : PORTS_WORDS) - 1; k >= 1; k--) {
			const uint32_t half = k == 1 || k == 7 || (link && (k == link + 2 || k == link + 4 || k == link + 6 || k == link + 12)) ? 0xffff : 0xffffffff;
			if (k == 2 || k == 3 || k == cap / 4 + 1 || (link && k == link + 8) || !((io->at(place, k * 4) ^ s->kept[i][k]) & half)) {
				continue;
			}
			io->set(place, k * 4, s->kept[i][k] & half);
			s->given[i]++;
		}
		if (i == PORTS_USB) {
			volatile uint32_t *const r = io->usb();
			if (!r || r[0] == 0xffffffff) {
				continue;
			}
			volatile uint32_t *const op = r + (r[0] & 0xff) / 4;
			for (int k = 0; k < 100 && (op[1] & 1 << 11); k++) {
				io->wait(1);
			}
			if ((op[1] & (1 << 11 | 1 << 12)) || op[14] != s->usb_config || op[12] != s->usb_table[0] || op[13] != s->usb_table[1]) {
				continue;                       // it forgot what macOS had told it
			}
			op[0] = op[0] | 1;
			for (int k = 0; k < 20 && (op[1] & 1); k++) {
				io->wait(1);
			}
			if (op[1] & 1) {
				continue;
			}
		}
		s->says[i] = PORT_BACK;
	}
}

// What keeps the whole chip from resting deeper? The chip's own answers, only read. Offsets of the power controller as in Linux 6.12
// (drivers/platform/x86/intel/pmc, Tiger Lake LP); PCI by the PCI specification. Shared with tests/rest_why.c.
#pragma once
#include <stdint.h>

enum { REST_POWER = 0xfe000000, REST_PCI = 0xe0000000, REST_HOST = 0x9a148086 };        // this laptop's; the host bridge's number proves the second
enum { REST_WORDS = 52, REST_DEVICES = 40, REST_OUT = 2 + REST_WORDS + REST_DEVICES * 4 };
// deep rests so far, ignored wishes, 25 waiting times (order of cnp_ltr_show_map), 6 words "was reached", 6 "is now", allowed kinds, 8 times of them, parts without power, settings
static const uint16_t rest_words[REST_WORDS] = { 0x193c, 0x1b0c,
	0x1b60, 0x1b64, 0x1b68, 0x1b6c, 0x1b70, 0x1b74, 0x1b78, 0x1b7c, 0x1b80, 0x1b84, 0x1bf0, 0x1b8c, 0x1b94, 0x1b98, 0x1b90, 0x1b9c, 0x1ba0, 0x1ba4, 0x1bf8, 0x1bf4,
	0x1bfc, 0x1c04, 0x1c08, 0x1b50, 0x1b54,
	0x1c3c, 0x1c40, 0x1c44, 0x1c48, 0x1c4c, 0x1c50, 0x1c5c, 0x1c60, 0x1c64, 0x1c68, 0x1c6c, 0x1c70, 0x1c78,
	0x1c80, 0x1c84, 0x1c88, 0x1c8c, 0x1c90, 0x1c94, 0x1c98, 0x1c9c, 0x1d90, 0x1d94, 0x1d98, 0x1818 };

// One device: place, number, its link (control, status), its power state; false: nobody there. `at` reads 4 bytes of its settings.
static inline int
rest_device(uint32_t place, uint32_t (*at)(uint32_t place, uint32_t offset), uint32_t out[4])
{
	const uint32_t number = at(place, 0);
	if (number == 0xffffffff || number == 0) {
		return 0;
	}
	out[0] = place;
	out[1] = number;
	out[2] = out[3] = 0xffffffff;
	if (!(at(place, 4) >> 20 & 1)) {
		return 1;
	}
	uint32_t next = at(place, 0x34) & 0xfc;
	for (int i = 0; i < 48 && next >= 0x40; i++) {
		const uint32_t head = at(place, next);
		if ((head & 0xff) == 0x10) {
			out[2] = at(place, next + 0x10);
		} else if ((head & 0xff) == 1) {
			out[3] = at(place, next + 4);
		}
		next = head >> 8 & 0xfc;
	}
	return 1;
}

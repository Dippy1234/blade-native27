// SPDX-License-Identifier: MIT
// Words of the DisplayPort side channel (AUX) and of a monitor's description (EDID). No hardware here: tests/test_thunder.py runs it.
#pragma once
#include <stdint.h>

enum { AUX_NATIVE_WRITE = 8, AUX_WRITE_MORE = 4, AUX_READ_MORE = 5, AUX_READ = 1, AUX_NATIVE_READ = 9 };

// The message as the chip's registers want it: first byte on top. Returns its length in bytes. `data` is one byte for a write.
static inline uint32_t
auxMessage(uint32_t words[2], uint32_t what, uint32_t address, uint32_t bytes, uint8_t data)
{
	const bool write = what == AUX_WRITE_MORE;
	words[0] = what << 28 | (address & 0xfffff) << 8 | (bytes - 1);
	words[1] = write ? (uint32_t)data << 24 : 0;
	return write ? 5 : 4;
}

// A write of up to 16 bytes to the monitor's own registers.
static inline uint32_t
auxTell(uint32_t words[5], uint32_t address, uint32_t bytes, const uint8_t *data)
{
	words[0] = (uint32_t)AUX_NATIVE_WRITE << 28 | (address & 0xfffff) << 8 | (bytes - 1);
	words[1] = words[2] = words[3] = words[4] = 0;
	for (uint32_t i = 0; i < bytes; i++) {
		words[1 + i / 4] |= (uint32_t)data[i] << (24 - i % 4 * 8);
	}
	return 4 + bytes;
}

static inline uint8_t
auxByte(const volatile uint32_t *words, uint32_t index)
{
	return (uint8_t)(words[index / 4] >> (24 - index % 4 * 8));
}

struct MonitorWords {
	bool right;
	uint32_t width, height, hertz;          // the size it likes best
	char name[14];
};

static inline MonitorWords
monitorRead(const uint8_t edid[128])
{
	static const uint8_t head[8] = {0, 255, 255, 255, 255, 255, 255, 0};
	MonitorWords m = {};
	uint8_t sum = 0;

	m.right = true;
	for (int i = 0; i < 128; i++) {
		sum = (uint8_t)(sum + edid[i]);
		if (i < 8 && edid[i] != head[i]) {
			m.right = false;
		}
	}
	m.right = m.right && sum == 0;
	const uint8_t *t = edid + 54;
	const uint32_t clock = (uint32_t)(t[0] | t[1] << 8) * 10000;
	m.width = t[2] | (t[4] & 0xf0u) << 4;
	m.height = t[5] | (t[7] & 0xf0u) << 4;
	const uint32_t all = (m.width + (t[3] | (t[4] & 15u) << 8)) * (m.height + (t[6] | (t[7] & 15u) << 8));
	m.hertz = clock && all ? (clock + all / 2) / all : 0;
	for (int d = 54; d < 126; d += 18) {
		if (edid[d] == 0 && edid[d + 1] == 0 && edid[d + 3] == 0xfc) {        // the name; the serial number (0xff) is left alone
			for (int i = 0; i < 13 && edid[d + 5 + i] >= 32 && edid[d + 5 + i] < 127; i++) {
				m.name[i] = (char)edid[d + 5 + i];
			}
		}
	}
	return m;
}

/*
 * What the built-in panel says of itself (EDID, over DisplayPort's side channel), for a colour profile (tools/panel_profile.py).
 * A choice of 60 Hz was tried on 2026-12-22: it did not show up on the Surface, and Dippy does not want it.
 */
#include "gpu/panel.h"

static uint8_t blade_panel_edid[EDID_BLOCK];

// One part of a transfer on the side channel's own I2C; the number of bytes that came, or -1.
static int32_t
blade_i2c_locked(uint8_t command, uint8_t address, const uint8_t *send, uint8_t *into, uint32_t length)
{
	uint8_t tx[8] = {(uint8_t)(command << 4), 0, address, (uint8_t)(length - 1)};
	if (send) {
		memcpy(tx + 4, send, length);                                   // 1 byte
	}
	for (uint32_t attempt = 0; attempt < 10; attempt++) {
		uint8_t rx[20] = {};
		uint32_t got = 0;
		if (!blade_dp_aux_xfer_locked(tx, send ? 4 + length : 4, rx, &got) || (rx[0] >> 4 & 3) == 2 || (rx[0] >> 6 & 3) == 2) {
			IOSleep(1);                                             // nothing, or "later"
			continue;
		}
		if (rx[0] >> 4) {
			return -1;
		}
		if (send) {
			return (int32_t)length;
		}
		const uint32_t n = got - 1 < length ? got - 1 : length;
		if (!n) {
			IOSleep(1);
			continue;
		}
		memcpy(into, rx + 1, n);
		return (int32_t)n;
	}
	return -1;
}

// The first block, `step` bytes at a time; the number of bytes that came. `again`: every part names its place and ends the transfer.
static uint32_t
blade_edid_read_locked(uint8_t *into, uint32_t step, bool again)
{
	uint32_t have = 0;
	uint8_t last;
	while (have < EDID_BLOCK) {
		const uint8_t from = (uint8_t)have;
		if ((!have || again) && blade_i2c_locked(4, 0x50, &from, nullptr, 1) != 1) {     // 4, 5: more follows; 1: the end
			break;
		}
		const uint32_t rest = EDID_BLOCK - have;
		const int32_t n = blade_i2c_locked(again ? 1 : 5, 0x50, nullptr, into + have, rest < step ? rest : step);
		if (n <= 0) {
			break;
		}
		have += (uint32_t)n;
	}
	if (!again) {
		(void)blade_i2c_locked(1, 0x50, nullptr, &last, 1);
	}
	return have;
}

// After blade_backlight_start(). The description without its serial number, or null.
static const uint8_t *
blade_panel_start(void)
{
	uint8_t *e = blade_panel_edid;
	if (!blade_gpu_chip.regs || !blade_bl_lock) {
		return nullptr;
	}
	// As Linux does it: the place once, then 16 bytes after 16 bytes. Then two more careful ways.
	static const struct { uint32_t step; bool again; } ways[] = {{16, false}, {16, true}, {1, false}};
	bool good = false;
	for (const auto &way : ways) {
		memset(e, 0, EDID_BLOCK);
		IOLockLock(blade_bl_lock);
		const uint32_t n = blade_edid_read_locked(e, way.step, way.again);
		IOLockUnlock(blade_bl_lock);
		good = n == EDID_BLOCK && edid_ok(e);
		blade_say("blade-panel: description by %u%s: %u bytes, %s (%02x %02x %02x %02x, version %u, sum %s)\n", way.step, way.again ? " again" : "",
		    n, good ? "good" : "not good", e[0], e[1], e[2], e[3], e[18], edid_block_ok(e) ? "right" : "wrong");
		if (good) {
			break;
		}
		IOSleep(5);
	}
	if (!good) {
		return nullptr;
	}
	edid_nameless(e);
	return e;
}

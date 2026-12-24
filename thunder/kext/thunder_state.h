// SPDX-License-Identifier: GPL-2.0-only
// What the Thunderbolt chip's words mean; names and bits as in Linux's drivers/thunderbolt/nhi_regs.h.
#pragma once
#include <stdint.h>

enum : uint32_t {
	THUNDER_READY = 0xc8, THUNDER_READY_BIT = 1u << 31,     // VS_CAP_9: the chip's firmware is up
	THUNDER_FORCE = 0xfc,                                   // VS_CAP_22: "force power" and the delay Intel asks for
	THUNDER_FIRMWARE = 0x39944,                             // REG_FW_STS
};

static inline uint32_t
thunderForce(uint32_t now)
{
	return (now & 0x00ffffff) | 0x22000000 | 2;
}

// Linux's icm_tgl_is_supported(): with bit 31 the firmware makes the connections itself.
static inline const char *
thunderOwner(uint32_t firmware)
{
	return firmware == ~0u ? "no answer" : firmware >> 31 ? "the laptop's firmware" : "nobody, macOS may";
}

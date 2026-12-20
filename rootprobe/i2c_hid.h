// The Blade's trackpad: ELAN 04F3:30A6, HID over I2C, on Intel's DesignWare controller (PCI 8086:43e8, 133 MHz).
// No interrupts and no DMA: the controller's FIFO holds every transfer whole. Register names as in its data sheet.
#pragma once
#include <stdint.h>

struct blade_i2c {
	void *context;
	uint32_t (*read)(void *, uint32_t);
	void (*write)(void *, uint32_t, uint32_t);
	void (*pause)(void *);          // about a millisecond
	uint16_t address, descriptor;   // set by blade_pad_find
	uint16_t command, data, input, input_max;
};

enum { IC_CON = 0, IC_TAR = 4, IC_DATA_CMD = 0x10, IC_SS_HCNT = 0x14, IC_SS_LCNT = 0x18, IC_FS_HCNT = 0x1c, IC_FS_LCNT = 0x20,
       IC_INTR_MASK = 0x30, IC_RAW_INTR = 0x34, IC_CLR_INTR = 0x40, IC_ENABLE = 0x6c, IC_RXFLR = 0x78, IC_SDA_HOLD = 0x7c,
       IC_ENABLE_STATUS = 0x9c, IC_COMP_TYPE = 0xfc, LPSS_RESETS = 0x204,
       RAW_ABORT = 1 << 6, RAW_STOP = 1 << 9, CMD_READ = 1 << 8, CMD_STOP = 1 << 9, CMD_RESTART = 1 << 10,
       BLADE_FIFO = 64, BLADE_REPORT = 11 };

static inline int
blade_i2c_enable(struct blade_i2c *b, uint32_t on)
{
	b->write(b->context, IC_ENABLE, on);
	for (int i = 0; i < 25; i++) {
		if ((b->read(b->context, IC_ENABLE_STATUS) & 1) == on) {
			return 1;
		}
		b->pause(b->context);
	}
	return 0;
}

static inline int
blade_i2c_setup(struct blade_i2c *b)
{
	b->write(b->context, LPSS_RESETS, 0);
	b->write(b->context, LPSS_RESETS, 7);
	b->pause(b->context);
	if (b->read(b->context, IC_COMP_TYPE) != 0x44570140 || !blade_i2c_enable(b, 0)) {
		return 0;
	}
	b->write(b->context, IC_INTR_MASK, 0);
	b->write(b->context, IC_CON, 0x65);             // master, fast mode, repeated start, no slave
	b->write(b->context, IC_FS_HCNT, 120);          // a little under 400 kHz at 133 MHz
	b->write(b->context, IC_FS_LCNT, 230);
	b->write(b->context, IC_SDA_HOLD, 40);
	return 1;
}

// Write, then read with a repeated start. Returns 1 only when the device answered and every byte came.
static inline int
blade_i2c_transfer(struct blade_i2c *b, uint16_t address, const uint8_t *out, uint32_t n_out, uint8_t *in, uint32_t n_in)
{
	uint32_t got = 0, total = n_out + n_in;

	if (total == 0 || total > BLADE_FIFO || !blade_i2c_enable(b, 0)) {
		return 0;
	}
	b->write(b->context, IC_TAR, address);
	if (!blade_i2c_enable(b, 1)) {
		return 0;
	}
	(void)b->read(b->context, IC_CLR_INTR);
	for (uint32_t i = 0; i < total; i++) {
		uint32_t word = i < n_out ? out[i] : CMD_READ;
		if (i == n_out && n_out) {
			word |= CMD_RESTART;
		}
		if (i == total - 1) {
			word |= CMD_STOP;
		}
		b->write(b->context, IC_DATA_CMD, word);
	}
	for (int i = 0; i < 25; i++) {
		b->pause(b->context);
		uint32_t raw = b->read(b->context, IC_RAW_INTR);
		if (raw & RAW_ABORT) {
			break;
		}
		while (got < n_in && b->read(b->context, IC_RXFLR)) {
			in[got++] = (uint8_t)b->read(b->context, IC_DATA_CMD);
		}
		if (got == n_in && (raw & RAW_STOP)) {
			return 1;
		}
	}
	(void)b->read(b->context, IC_CLR_INTR);
	blade_i2c_enable(b, 0);
	return 0;
}

static inline uint16_t
blade_le16(const uint8_t *p)
{
	return (uint16_t)(p[0] | p[1] << 8);
}

// The HID descriptor must be this exact trackpad's.
static inline int
blade_pad_at(struct blade_i2c *b, uint16_t address, uint16_t reg)
{
	uint8_t out[2] = { (uint8_t)reg, (uint8_t)(reg >> 8) }, d[30];

	if (!blade_i2c_transfer(b, address, out, 2, d, sizeof(d)) || blade_le16(d) != 30 || blade_le16(d + 2) != 0x0100 ||
	    blade_le16(d + 20) != 0x04f3 || blade_le16(d + 22) != 0x30a6) {
		return 0;
	}
	b->address = address;
	b->descriptor = reg;
	b->input = blade_le16(d + 8);
	b->input_max = blade_le16(d + 10);
	b->command = blade_le16(d + 16);
	b->data = blade_le16(d + 18);
	return b->input_max >= BLADE_REPORT;
}

static inline int
blade_pad_find(struct blade_i2c *b)
{
	static const uint16_t regs[2] = { 0x0001, 0x0020 };

	for (int r = 0; r < 2; r++) {
		if (blade_pad_at(b, 0x15, regs[r])) {   // ELAN's usual address
			return 1;
		}
	}
	for (uint16_t a = 0x08; a < 0x78; a++) {
		for (int r = 0; r < 2; r++) {
			if (blade_pad_at(b, a, regs[r])) {
				return 1;
			}
		}
	}
	return 0;
}

// Power on, reset, and the plain mouse reports (input mode 0) instead of the finger reports.
static inline int
blade_pad_start(struct blade_i2c *b)
{
	const uint8_t lo = (uint8_t)b->command, hi = (uint8_t)(b->command >> 8);
	const uint8_t power[4] = { lo, hi, 0x00, 0x08 }, reset[4] = { lo, hi, 0x00, 0x01 };
	const uint8_t mouse[11] = { lo, hi, 0x33, 0x03, (uint8_t)b->data, (uint8_t)(b->data >> 8), 5, 0, 3, 0, 0 };
	uint8_t answer[2] = { 0xff, 0xff };

	if (!blade_i2c_transfer(b, b->address, power, 4, 0, 0)) {
		return 0;
	}
	for (int i = 0; i < 60; i++) {
		b->pause(b->context);
	}
	if (!blade_i2c_transfer(b, b->address, reset, 4, 0, 0)) {
		return 0;
	}
	for (int i = 0; i < 100; i++) {                 // it says it is done with a length of zero
		b->pause(b->context);
	}
	(void)blade_i2c_transfer(b, b->address, 0, 0, answer, 2);
	return blade_i2c_transfer(b, b->address, mouse, sizeof(mouse), 0, 0);
}

// 1: a new mouse report in out (buttons, x, y). 0: nothing new. -1: the bus failed.
static inline int
blade_pad_poll(struct blade_i2c *b, uint8_t out[3])
{
	uint8_t d[BLADE_REPORT];

	if (!blade_i2c_transfer(b, b->address, 0, 0, d, sizeof(d))) {
		return -1;
	}
	if (blade_le16(d) != BLADE_REPORT || d[2] != 1) {
		return 0;
	}
	out[0] = d[3] & 3;
	out[1] = d[4];
	out[2] = d[5];
	return 1;
}

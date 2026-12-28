// Intel's display firmware (tgl_dmc_ver2_12.bin of linux-firmware): only its main part. Layout, checks and the two handlers left off as in Linux 6.12's
// i915 (display/intel_dmc.c, intel_dmc_regs.h). Nothing here touches the chip. Shared with tests/screen_deep.cpp.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum : uint32_t { DMC_FILE_MOST = 0x6000, DMC_PLACE = 0x80000, DMC_PLACE_END = 0x8f000, DMC_SET = 0x8f000, DMC_SET_END = 0x90000, DMC_SETTINGS = 20,
	DMC_EVENT = 0x8f034, DMC_HANDLER = 0x8f004, DMC_EVENTS = 8, DMC_EVENT_NEVER = 0x00030100 };
struct dmc_program { uint32_t place, words, at, settings, where[DMC_SETTINGS], what[DMC_SETTINGS]; };      // at: byte of the file where the words begin

static inline uint32_t
dmc_word(const uint8_t *file, size_t at)
{
	return (uint32_t)file[at] | (uint32_t)file[at + 1] << 8 | (uint32_t)file[at + 2] << 16 | (uint32_t)file[at + 3] << 24;
}

static inline bool
dmc_read(const uint8_t *file, size_t size, dmc_program *p)
{
	const size_t package = 128, rows = package + 16, headers = package + 400;

	if (size < headers + 256 || size > DMC_FILE_MOST || (size & 3) || dmc_word(file, 4) != 32 || file[package] != 100 || file[package + 1] != 2) {
		return false;
	}
	const uint32_t count = dmc_word(file, package + 12);
	uint32_t i = 0;
	for (; i < count && i < 32; i++) {
		const uint8_t *row = file + rows + i * 12;
		if (row[1] == 0 && row[2] == '*' && row[3] == '*') {      // this file has one main part for every chip of the kind
			break;
		}
	}
	if (count > 32 || i == count) {
		return false;
	}
	const uint32_t offset = dmc_word(file, rows + i * 12 + 4);
	if (offset > DMC_FILE_MOST / 4 || headers + offset * 4 + 256 > size) {
		return false;
	}
	const size_t h = headers + offset * 4;
	p->words = dmc_word(file, h + 12);
	p->place = dmc_word(file, h + 20);
	p->settings = dmc_word(file, h + 92);
	p->at = (uint32_t)h + 256;
	if (file[h + 4] != 64 || file[h + 5] != 3 || p->settings > DMC_SETTINGS || !p->words || p->words > (size - p->at) / 4 || p->place != DMC_PLACE ||
	    p->words > (DMC_PLACE_END - DMC_PLACE) / 4) {
		return false;
	}
	for (uint32_t k = 0; k < p->settings; k++) {
		p->where[k] = dmc_word(file, h + 96 + k * 4);
		p->what[k] = dmc_word(file, h + 176 + k * 4);
		if (p->where[k] < DMC_SET || p->where[k] >= DMC_SET_END || (p->where[k] & 3)) {
			return false;
		}
		const bool event = p->where[k] >= DMC_EVENT && p->where[k] < DMC_EVENT + DMC_EVENTS * 4;
		const uint32_t kind = p->what[k] >> 8 & 0xff;
		if (event && (kind == 0xbf || kind == 0x32)) {            // a thousand times a second, and at every refresh: not used
			p->what[k] = DMC_EVENT_NEVER;
		}
	}
	return true;
}

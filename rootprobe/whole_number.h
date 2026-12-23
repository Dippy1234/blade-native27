// A program's decimal number (IEEE 754, 64 bits) as a whole one, without the processor's decimal unit. The kernel's reader of programs' lists
// (OSSerializeBinary.cpp) is compiled without that unit and hands decimals over on the stack; OSNumber.cpp is compiled with it and looks in a
// register. So every decimal arrived as something else: an IOSurface asked for as 512.0 x 400.0 was refused, and Preview's pictures vanished
// after a second (2026-12-23). What follows the point is dropped, as OSNumber's own questions for a whole number do.
#pragma once
#include <stdint.h>

static inline int64_t blade_whole_number(uint64_t bits)
{
	const int power = (int)(bits >> 52 & 0x7ff) - 1023;
	const uint64_t digits = (bits & ((1ULL << 52) - 1)) | 1ULL << 52;
	const int below_zero = (int)(bits >> 63);
	uint64_t whole;

	if (power < 0) {
		return 0;
	}
	if (power > 62) {                       // too big, endless, or no number at all
		return below_zero ? INT64_MIN : INT64_MAX;
	}
	whole = power <= 52 ? digits >> (52 - power) : digits << (power - 52);
	return below_zero ? -(int64_t)whole : (int64_t)whole;
}

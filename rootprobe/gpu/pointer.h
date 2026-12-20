// The pointer as a picture of its own that the screen's chip lays over the desktop: the parts without hardware.
#pragma once
#include <stdint.h>

enum : uint32_t { POINTER_SIDE = 256, POINTER_SLOT = POINTER_SIDE * POINTER_SIDE * 4 };

// The chip's square sizes; 0: too big.
static inline uint32_t
pointer_side(uint32_t width, uint32_t height)
{
	const uint32_t most = width > height ? width : height;
	return most <= 64 ? 64 : most <= 128 ? 128 : most <= 256 ? 256 : 0;
}

// Colours of 32 bits, with transparency.
static inline uint32_t
pointer_mode(uint32_t side)
{
	return side == 64 ? 0x27 : side == 128 ? 0x22 : 0x23;
}

static inline uint32_t
pointer_place(int32_t x, int32_t y)
{
	return (x < 0 ? 0x8000u | (uint32_t)-x : (uint32_t)x) | (y < 0 ? 0x8000u | (uint32_t)-y : (uint32_t)y) << 16;
}

static inline bool
pointer_seen(int32_t x, int32_t y, int32_t side, int32_t width, int32_t height)
{
	return x > -side && y > -side && x < width && y < height;
}

// macOS hands over plain colours; the chip wants them multiplied by the transparency.
static inline uint32_t
pointer_pixel(uint32_t p)
{
	const uint32_t a = p >> 24;
	uint32_t out = a << 24;
	for (int shift = 0; shift < 24; shift += 8) {
		out |= ((p >> shift & 255) * a + 127) / 255 << shift;
	}
	return out;
}

static inline void
pointer_picture(uint32_t *to, uint32_t side, const uint32_t *from, uint32_t width, uint32_t height)
{
	for (uint32_t y = 0; y < side; y++) {
		for (uint32_t x = 0; x < side; x++) {
			to[y * side + x] = x < width && y < height ? pointer_pixel(from[y * width + x]) : 0;
		}
	}
}

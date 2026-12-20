#include "../../rootprobe/gpu/pointer.h"
#include <assert.h>
#include <stdio.h>
#include <vector>
int main()
{
	assert(pointer_side(1, 1) == 64 && pointer_side(64, 65) == 128 && pointer_side(256, 3) == 256 && !pointer_side(257, 1));
	assert(pointer_place(5, 7) == 0x70005 && pointer_place(-5, 7) == 0x78005 && pointer_place(2559, -1) == 0x800109ffu);
	assert(pointer_seen(-63, 0, 64, 2560, 1440) && !pointer_seen(-64, 0, 64, 2560, 1440) && !pointer_seen(2560, 0, 64, 2560, 1440));
	assert(pointer_pixel(0xff123456) == 0xff123456 && pointer_pixel(0x00ffffff) == 0 && pointer_pixel(0x80ff0000) == 0x80800000);
	std::vector<uint32_t> in(32 * 16, 0xff0000ffu), out(64 * 64, 0xdeadbeef);
	pointer_picture(out.data(), 64, in.data(), 32, 16);
	for (uint32_t y = 0; y < 64; y++) for (uint32_t x = 0; x < 64; x++) assert(out[y * 64 + x] == (x < 32 && y < 16 ? 0xff0000ffu : 0));
	puts("pointer: all right");
}

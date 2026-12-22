// Tiger Lake graphics (Gen12): the memory image of a context a ring, an address space, and the copy engine's commands.
// Register numbers and the image's layout: Intel's Tiger Lake programmer's reference, volumes 2 and 8. Shared with the tests.
#pragma once
#include <stdint.h>

#define GPU_MASKED_ON(bits)  ((uint32_t)(bits) << 16 | (uint32_t)(bits))
#define GPU_MASKED_OFF(bits) ((uint32_t)(bits) << 16)
#define GPU_LRI(count)       (0x22u << 23 | 1u << 19 | 1u << 12 | (2u * (count) - 1))   // of this engine, posted

enum {  // words of the register image, value slots
	CTX_CONTROL = 3, CTX_HEAD = 5, CTX_TAIL = 7, CTX_START = 9, CTX_RING_CTL = 11, CTX_PML4_HIGH = 49, CTX_PML4_LOW = 51,
	CTX_WORDS = 1024
};
enum { GPU_RENDER = 0, GPU_VIDEO = 1, GPU_COPY = 3 };  // engine classes

static inline void
gpu_context_image(uint32_t *image, uint32_t base, uint64_t pml4, uint32_t ring, uint32_t ring_size, uint32_t tail, int engine)
{
	static const uint16_t first[] = {0x244, 0x034, 0x030, 0x038, 0x03c, 0x168, 0x140, 0x110, 0x1c0, 0x1c4, 0x1c8, 0x180, 0x2b4};
	static const uint16_t second[] = {0x3a8, 0x28c, 0x288, 0x284, 0x280, 0x27c, 0x278, 0x274, 0x270};
	uint32_t at = 1;

	for (uint32_t i = 0; i < CTX_WORDS; i++) {
		image[i] = 0;
	}
	image[at++] = GPU_LRI(13);
	for (int i = 0; i < 13; i++, at += 2) {
		image[at] = base + first[i];
	}
	at += 5;
	image[at++] = GPU_LRI(9);
	for (int i = 0; i < 9; i++, at += 2) {
		image[at] = base + second[i];
	}
	if (engine == GPU_RENDER) {
		image[at++] = GPU_LRI(3);
		image[at] = base + 0x1b0;
		image[at + 2] = base + 0x5a8;
		image[at + 4] = base + 0x5ac;
		at += 6 + 6;
		image[at++] = (0x22u << 23 | 1u << 19 | 1);
		image[at] = base + 0x0c8;
		at += 2;
	}
	image[at] = 0x0au << 23 | 1;                            // end of the image
	// Bit 3: no switch on a wait. Bit 0: nothing but this ring is restored, as the image holds no earlier state.
	image[CTX_CONTROL] = GPU_MASKED_ON(1u << 3 | 1u << 0);
	image[CTX_HEAD] = 0;
	image[CTX_TAIL] = tail;
	image[CTX_START] = ring;
	image[CTX_RING_CTL] = (ring_size - 4096) | 1;
	image[CTX_PML4_HIGH] = (uint32_t)(pml4 >> 32);
	image[CTX_PML4_LOW] = (uint32_t)pml4;
}

// An address space: four levels of tables, taken from one contiguous block. Page 0 is the top.
struct gpu_space {
	uint64_t *table;
	uint64_t physical;
	uint32_t pages, used;
};

static inline int
gpu_map(struct gpu_space *space, uint64_t address, uint64_t physical)
{
	uint32_t page = 0;

	if (!space->used) {
		space->used = 1;
	}
	for (int shift = 39; shift > 12; shift -= 9) {
		uint64_t *entry = &space->table[page * 512 + (address >> shift & 511)];
		if (!*entry) {
			if (space->used >= space->pages) {
				return 0;
			}
			*entry = (space->physical + (uint64_t)space->used++ * 4096) | 3;
		}
		page = (uint32_t)(((*entry & ~4095ull) - space->physical) >> 12);
	}
	space->table[page * 512 + (address >> 12 & 511)] = physical | 3;
	return 1;
}

// The copy engine's own addresses go through the context's address space; linear, 32 bits a pixel.
static inline uint32_t
gpu_fill(uint32_t *to, uint64_t address, uint32_t pitch, uint32_t x, uint32_t y, uint32_t side, uint32_t colour)
{
	to[0] = 2u << 29 | 0x50u << 22 | 3u << 20 | 5;
	to[1] = 3u << 24 | 0xf0u << 16 | pitch;
	to[2] = y << 16 | x;
	to[3] = (y + side) << 16 | (x + side);
	to[4] = (uint32_t)address;
	to[5] = (uint32_t)(address >> 32);
	to[6] = colour;
	return 7;
}

static inline uint32_t
gpu_copy(uint32_t *to, uint64_t target, uint64_t source, uint32_t pitch, uint32_t width, uint32_t height)
{
	to[0] = 2u << 29 | 0x53u << 22 | 3u << 20 | 8;
	to[1] = 3u << 24 | 0xccu << 16 | pitch;
	to[2] = 0;
	to[3] = height << 16 | width;
	to[4] = (uint32_t)target;
	to[5] = (uint32_t)(target >> 32);
	to[6] = 0;
	to[7] = pitch;
	to[8] = (uint32_t)source;
	to[9] = (uint32_t)(source >> 32);
	return 10;
}

// Store `value` at `result` (global table), run the list at `batch` (address space; none if 0), wait for it, store value + 1.
// Returns the ring's tail in bytes.
static inline uint32_t
gpu_ring(uint32_t *ring, uint32_t result, uint32_t value, uint64_t batch, int engine)
{
	uint32_t at = 0;

	ring[at++] = 0x08u << 23 | 1;                           // arbitration on
	ring[at++] = 0x20u << 23 | 1u << 22 | 2;                // store a word, global address
	ring[at++] = result;
	ring[at++] = 0;
	ring[at++] = value;
	if (batch) {
		ring[at++] = 0x31u << 23 | 1u << 8 | 1;
		ring[at++] = (uint32_t)batch;
		ring[at++] = (uint32_t)(batch >> 32);
	}
	if (engine == GPU_COPY) {
		ring[at++] = 0x26u << 23 | 2;                   // wait for the copies
		ring[at++] = 0;
		ring[at++] = 0;
		ring[at++] = 0;
	}
	ring[at++] = 0x20u << 23 | 1u << 22 | 2;
	ring[at++] = result + 4;
	ring[at++] = 0;
	ring[at++] = value + 1;
	ring[at++] = 0x08u << 23 | 1;
	while (at & 15) {
		ring[at++] = 0;
	}
	return at * 4;
}

// What the engine is told: the context's global address and how to read it, then which engine.
static inline uint64_t
gpu_descriptor(uint32_t context, int engine, uint32_t id)
{
	return context | 1u | 1u << 2 | 3u << 3 | 1u << 8 | (uint64_t)id << 37 | (uint64_t)engine << 61;
}

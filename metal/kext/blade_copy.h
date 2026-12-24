// A finished picture into the display chip's memory. The chip does not look into the processor's caches, and the address that
// IOBufferMemoryDescriptor::getBytesNoCopy() gives for its pictures (rootprobe/flip.inc) can be a cached one although
// write-combined memory was asked for: parts of an older picture then show as short dashes until the caches let go of the new one.
// movnti writes to memory past the caches, and drops a cached copy of the line; it uses no vector registers.
#pragma once
#include <stddef.h>
#include <stdint.h>

// Lines of 64 bytes that hold nothing at all, not even the "solid" value every painted dot has: never painted, or an old line of the
// processor's cache in place of what the graphics chip wrote to memory.
struct BladeBlank { size_t lines, first, last; };		// first and last: bytes from the start

// Without the last fence: whoever copies many rows makes one at the end.
static inline BladeBlank bladeScreenStore(void *to, const void *from, size_t size)
{
	BladeBlank blank = { 0, 0, 0 };
	uint8_t *d = (uint8_t *)to;
	const uint8_t *s = (const uint8_t *)from;
	const size_t whole = size & ~(size_t)63;
	for (size_t at = 0; at < whole; at += 64) {
		uint64_t w[8];
		__builtin_memcpy(w, s + at, 64);
		if (!(w[0] | w[1] | w[2] | w[3] | w[4] | w[5] | w[6] | w[7])) {
			if (!blank.lines++) blank.first = at;
			blank.last = at;
		}
		uint64_t *q = (uint64_t *)(void *)(d + at);
		__asm__ volatile("movnti %1, %0" : "=m"(q[0]) : "r"(w[0]));
		__asm__ volatile("movnti %1, %0" : "=m"(q[1]) : "r"(w[1]));
		__asm__ volatile("movnti %1, %0" : "=m"(q[2]) : "r"(w[2]));
		__asm__ volatile("movnti %1, %0" : "=m"(q[3]) : "r"(w[3]));
		__asm__ volatile("movnti %1, %0" : "=m"(q[4]) : "r"(w[4]));
		__asm__ volatile("movnti %1, %0" : "=m"(q[5]) : "r"(w[5]));
		__asm__ volatile("movnti %1, %0" : "=m"(q[6]) : "r"(w[6]));
		__asm__ volatile("movnti %1, %0" : "=m"(q[7]) : "r"(w[7]));
	}
	if (size > whole) {
		for (size_t at = whole; at < size; at++) d[at] = s[at];
		__asm__ volatile("mfence" ::: "memory");
		for (uintptr_t line = (uintptr_t)(d + whole) & ~(uintptr_t)63; line < (uintptr_t)(d + size); line += 64)
			__asm__ volatile("clflush (%0)" :: "r"(line) : "memory");
	}
	return blank;
}

static inline BladeBlank bladeScreenCopy(void *to, const void *from, size_t size)
{
	const BladeBlank blank = bladeScreenStore(to, from, size);
	__asm__ volatile("sfence" ::: "memory");
	return blank;
}

static inline uint32_t bladeTenToEight(uint32_t p)
{
	return 0xff000000u | (p >> 22 & 255) << 16 | (p >> 12 & 255) << 8 | (p >> 2 & 255);
}

// The processor forgets its copies of these lines and reads memory next time.
static inline void bladeForget(const void *at, size_t size)
{
	__asm__ volatile("mfence" ::: "memory");
	for (uintptr_t line = (uintptr_t)at & ~(uintptr_t)63; line < (uintptr_t)at + size; line += 64)
		__asm__ volatile("clflushopt (%0)" :: "r"(line) : "memory");
	__asm__ volatile("mfence" ::: "memory");
}

// A whole picture. With blank lines in it, it is taken again: at once with the cache emptied, then 4 ms later. Which of the two helps tells
// the cause: old lines in the cache, or a picture taken too early. A picture that is blank in truth stays so: after eight of
// those in a row only every 64th is tried.
// `rows` rows of `line` bytes; the rows start `toRow` and `fromRow` bytes apart. WindowServer's rows are longer than the screen's (9728 and 9600).
static inline BladeBlank bladeRowsCopy(void *to, size_t toRow, const void *from, size_t fromRow, size_t line, size_t rows)
{
	if (toRow == line && fromRow == line) return bladeScreenCopy(to, from, line * rows);
	BladeBlank all = { 0, 0, 0 };
	for (size_t y = 0; y < rows; y++) {
		const BladeBlank b = bladeScreenStore((uint8_t *)to + y * toRow, (const uint8_t *)from + y * fromRow, line);
		if (!b.lines) continue;
		if (!all.lines) all.first = y * line + b.first;
		all.last = y * line + b.last;
		all.lines += b.lines;
	}
	__asm__ volatile("sfence" ::: "memory");
	return all;
}

struct BladePicture { BladeBlank found; size_t emptied, later; bool tried; };
static inline BladePicture bladePictureCopy(void *to, size_t toRow, const void *from, size_t fromRow, size_t line, size_t rows, void (*wait)(unsigned), uint32_t *useless)
{
	BladePicture p = { bladeRowsCopy(to, toRow, from, fromRow, line, rows), 0, 0, false };
	p.emptied = p.later = p.found.lines;
	if (!p.found.lines) return p;
	if (*useless >= 8 && (++*useless & 63)) return p;
	p.tried = true;
	bladeForget(from, fromRow * rows);
	p.emptied = p.later = bladeRowsCopy(to, toRow, from, fromRow, line, rows).lines;
	if (p.emptied) {
		wait(4);
		bladeForget(from, fromRow * rows);
		p.later = bladeRowsCopy(to, toRow, from, fromRow, line, rows).lines;
	}
	if (p.later < p.found.lines) *useless = 0;
	else if (*useless < 8) ++*useless;
	return p;
}

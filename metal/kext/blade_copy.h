// A finished picture into the display chip's memory. The chip does not look into the processor's caches, and the address that
// IOBufferMemoryDescriptor::getBytesNoCopy() gives for its pictures (rootprobe/flip.inc) can be a cached one although
// write-combined memory was asked for: parts of an older picture then show as short dashes until the caches let go of the new one.
// movnti writes to memory past the caches, and drops a cached copy of the line; it uses no vector registers.
#pragma once
#include <stddef.h>
#include <stdint.h>

static inline void bladeScreenCopy(void *to, const void *from, size_t size)
{
	uint8_t *d = (uint8_t *)to;
	const uint8_t *s = (const uint8_t *)from;
	const size_t whole = size & ~(size_t)63;
	for (size_t at = 0; at < whole; at += 64) {
		uint64_t w[8];
		__builtin_memcpy(w, s + at, 64);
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
	__asm__ volatile("sfence" ::: "memory");
}

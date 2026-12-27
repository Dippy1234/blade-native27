/*
 * SHA-256 with the processor's own SHA instructions (Intel's published order of them). Each page of a program is checked once by its SHA-256
 * when it is first used: Apple's library code needs 12.2 us for 4 KB on this chip, this 3.9 (2026-12-27). Compiled by itself, with vector
 * registers allowed; the kernel enters only through sha_save.S, which keeps those registers for the program that owns them.
 */
#include <immintrin.h>

typedef unsigned int u32;
static const u32 K[64] __attribute__((aligned(16))) = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
	0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
	0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
	0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };

#define ROUNDS(i, w) do { \
	__m128i x = _mm_add_epi32(w, _mm_load_si128((const __m128i *)(K + 4 * (i)))); \
	cdgh = _mm_sha256rnds2_epu32(cdgh, abef, x); \
	abef = _mm_sha256rnds2_epu32(abef, cdgh, _mm_shuffle_epi32(x, 0x0e)); \
} while (0)
/* the next four words from the last sixteen */
#define NEXT(a, b, c, d) \
	a = _mm_sha256msg2_epu32(_mm_add_epi32(_mm_sha256msg1_epu32(a, b), _mm_alignr_epi8(d, c, 4)), d)

void blade_sha_blocks(u32 state[8], const unsigned char *at, unsigned long blocks);
void
blade_sha_blocks(u32 state[8], const unsigned char *at, unsigned long blocks)
{
	const __m128i turn = _mm_set_epi64x(0x0c0d0e0f08090a0bLL, 0x0405060700010203LL);
	__m128i t = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *)state), 0xb1);
	__m128i cdgh = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *)(state + 4)), 0x1b);
	__m128i abef = _mm_alignr_epi8(t, cdgh, 8);
	cdgh = _mm_blend_epi16(cdgh, t, 0xf0);

	for (; blocks; blocks--, at += 64) {
		const __m128i abef_before = abef, cdgh_before = cdgh;
		__m128i a = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)at), turn);
		__m128i b = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(at + 16)), turn);
		__m128i c = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(at + 32)), turn);
		__m128i d = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(at + 48)), turn);
		ROUNDS(0, a); ROUNDS(1, b); ROUNDS(2, c); ROUNDS(3, d);
		NEXT(a, b, c, d); ROUNDS(4, a); NEXT(b, c, d, a); ROUNDS(5, b); NEXT(c, d, a, b); ROUNDS(6, c); NEXT(d, a, b, c); ROUNDS(7, d);
		NEXT(a, b, c, d); ROUNDS(8, a); NEXT(b, c, d, a); ROUNDS(9, b); NEXT(c, d, a, b); ROUNDS(10, c); NEXT(d, a, b, c); ROUNDS(11, d);
		NEXT(a, b, c, d); ROUNDS(12, a); NEXT(b, c, d, a); ROUNDS(13, b); NEXT(c, d, a, b); ROUNDS(14, c); NEXT(d, a, b, c); ROUNDS(15, d);
		abef = _mm_add_epi32(abef, abef_before);
		cdgh = _mm_add_epi32(cdgh, cdgh_before);
	}
	t = _mm_shuffle_epi32(abef, 0x1b);
	cdgh = _mm_shuffle_epi32(cdgh, 0xb1);
	_mm_storeu_si128((__m128i *)state, _mm_blend_epi16(t, cdgh, 0xf0));
	_mm_storeu_si128((__m128i *)(state + 4), _mm_alignr_epi8(cdgh, t, 8));
}

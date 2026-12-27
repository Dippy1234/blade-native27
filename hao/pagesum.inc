/* The page hashes of a signature (SHA-256), with the processor's SHA instructions, two pages at a time, and on up to four threads for a big file: the same check on the same bytes as
 * CommonCrypto's, which has no such path on this processor family's Macs (0.45 GB/s; every program of an app hashes its whole 200 MB framework). The threads only read and calculate. */
#include <immintrin.h>
#include <pthread.h>
#include <signal.h>
#include <sys/sysctl.h>
#include "hao/cpufeat.h"
static const uint32_t ps_k[64] __attribute__((aligned(16))) = {
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
/* the digests of two messages of n bytes each, n a multiple of 64 */
__attribute__((target("sha,sse4.1,ssse3"))) static void ps_two(const uint8_t *pa, const uint8_t *pb, size_t n, uint8_t oa[32], uint8_t ob[32])
{
    const __m128i swap = _mm_set_epi64x(0x0c0d0e0f08090a0bull, 0x0405060700010203ull);
    __m128i s[2][2], w[2][4], was[2][2];
    const uint8_t *p[2] = {pa, pb};
    uint8_t end[64] = {0x80};
    for (int k = 0; k < 8; k++) end[63 - k] = (uint8_t)((uint64_t)n * 8 >> 8 * k);
    for (int m = 0; m < 2; m++) {
        s[m][0] = _mm_set_epi32(0x6a09e667, (int)0xbb67ae85, 0x510e527f, (int)0x9b05688c);   /* a b e f */
        s[m][1] = _mm_set_epi32(0x3c6ef372, (int)0xa54ff53a, 0x1f83d9ab, 0x5be0cd19);        /* c d g h */
    }
    for (size_t at = 0; at <= n; at += 64) {
        for (int m = 0; m < 2; m++) {
            const uint8_t *q = at < n ? p[m] + at : end;
            for (int j = 0; j < 4; j++) w[m][j] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(q + 16 * j)), swap);
            was[m][0] = s[m][0]; was[m][1] = s[m][1];
        }
#pragma clang loop unroll(full)
        for (int r = 0; r < 16; r++) {
            const __m128i k = _mm_load_si128((const __m128i *)(ps_k + 4 * r));
            __m128i x[2];
#pragma clang loop unroll(full)
            for (int m = 0; m < 2; m++) {
                if (r >= 4)
                    w[m][r & 3] = _mm_sha256msg2_epu32(_mm_add_epi32(_mm_sha256msg1_epu32(w[m][r & 3], w[m][(r + 1) & 3]),
                                                                     _mm_alignr_epi8(w[m][(r + 3) & 3], w[m][(r + 2) & 3], 4)), w[m][(r + 3) & 3]);
                x[m] = _mm_add_epi32(w[m][r & 3], k);
            }
            s[0][1] = _mm_sha256rnds2_epu32(s[0][1], s[0][0], x[0]);
            s[1][1] = _mm_sha256rnds2_epu32(s[1][1], s[1][0], x[1]);
            s[0][0] = _mm_sha256rnds2_epu32(s[0][0], s[0][1], _mm_shuffle_epi32(x[0], 0x0E));
            s[1][0] = _mm_sha256rnds2_epu32(s[1][0], s[1][1], _mm_shuffle_epi32(x[1], 0x0E));
        }
        for (int m = 0; m < 2; m++) { s[m][0] = _mm_add_epi32(s[m][0], was[m][0]); s[m][1] = _mm_add_epi32(s[m][1], was[m][1]); }
    }
    uint8_t *o[2] = {oa, ob};
    for (int m = 0; m < 2; m++) {
        uint32_t f[4], c[4], d[8];
        _mm_storeu_si128((__m128i *)f, s[m][0]); _mm_storeu_si128((__m128i *)c, s[m][1]);
        d[0] = f[3]; d[1] = f[2]; d[2] = c[3]; d[3] = c[2]; d[4] = f[1]; d[5] = f[0]; d[6] = c[1]; d[7] = c[0];
        for (int j = 0; j < 8; j++) { uint32_t v = __builtin_bswap32(d[j]); memcpy(o[m] + 4 * j, &v, 4); }
    }
}
typedef struct { const uint8_t *bytes, *slots; uint64_t page, from, to, bad; unsigned size; bool sha; } ps_part;
/* the first page of [from, to) that is not what its slot says, or to */
static void *ps_check(void *arg)
{
    ps_part *c = arg;
    c->bad = c->to;
    for (uint64_t i = c->from; i < c->to; i += 2) {
        const uint64_t j = i + 1 < c->to ? i + 1 : i;
        uint8_t a[32], b[32];
        if (c->sha) ps_two(c->bytes + i * c->page, c->bytes + j * c->page, (size_t)c->page, a, b);
        else {                                                   /* no SHA instructions (every Intel Mac): Apple's code */
            CC_SHA256(c->bytes + i * c->page, (CC_LONG)c->page, a);
            CC_SHA256(c->bytes + j * c->page, (CC_LONG)c->page, b);
        }
        if (memcmp(a, c->slots + i * c->size, c->size)) { c->bad = i; break; }
        if (memcmp(b, c->slots + j * c->size, c->size)) { c->bad = j; break; }
    }
    return NULL;
}
/* how many whole pages at the start are right: all of them, or the number of the first wrong one */
static uint64_t ps_whole(const uint8_t *bytes, const uint8_t *slots, unsigned size, uint64_t page, uint64_t n)
{
    enum { MOST = 8 };
    const bool sha = (hao_cpu_host() & HAO_CPU_SHA) != 0;
    int cores = 0;
    size_t cl = sizeof cores;
    if (sysctlbyname("hw.physicalcpu", &cores, &cl, NULL, 0) != 0 || cores < 1) cores = 1;
    if (cores > MOST) cores = MOST;
    ps_part c[MOST];
    pthread_t t[MOST];
    bool on[MOST] = {false};
    const int parts = n * page >= 16u << 20 ? cores : 1;
    sigset_t all, old;
    sigfillset(&all);
    if (parts > 1) pthread_sigmask(SIG_BLOCK, &all, &old);          /* the threads inherit it: no signal of the program lands on them */
    for (int k = parts - 1; k >= 0; k--) {
        c[k] = (ps_part){bytes, slots, page, n * (unsigned)k / (unsigned)parts, n * (unsigned)(k + 1) / (unsigned)parts, 0, size, sha};
        on[k] = k && pthread_create(&t[k], NULL, ps_check, &c[k]) == 0;
    }
    if (parts > 1) pthread_sigmask(SIG_SETMASK, &old, NULL);
    for (int k = 0; k < parts; k++) if (!on[k]) ps_check(&c[k]);
    for (int k = 0; k < parts; k++) if (on[k]) pthread_join(t[k], NULL);
    for (int k = 0; k < parts; k++) if (c[k].bad != c[k].to) return c[k].bad;
    return n;
}

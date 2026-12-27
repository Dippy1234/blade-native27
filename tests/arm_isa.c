/* The processor abilities hao tells ARM programs about (hostcpu.c), each against published values or plain C. */
#include <arm_acle.h>
#include <arm_neon.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>
static int bad; static uint64_t seed = 88172645463325252ull;
static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; }
#define CHECK(name, ok) do { if (!(ok)) { printf("WRONG %s\n", name); bad = 1; } } while (0)
static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static void sha(void)
{
    uint8_t b[64] = "abc\x80"; b[63] = 24; uint32x4_t w[4];
    for (int k = 0; k < 4; k++) w[k] = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(b + 16 * k)));
    uint32_t i[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}, o[8];
    uint32x4_t x = vld1q_u32(i), y = vld1q_u32(i + 4), m[4]; memcpy(m, w, sizeof m);
    for (int r = 0; r < 16; r++) { uint32x4_t t = vaddq_u32(m[0], vld1q_u32(K + 4 * r)), q = x; x = vsha256hq_u32(x, y, t); y = vsha256h2q_u32(y, q, t);
        uint32x4_t n = vsha256su1q_u32(vsha256su0q_u32(m[0], m[1]), m[2], m[3]); m[0] = m[1]; m[1] = m[2]; m[2] = m[3]; m[3] = n; }
    vst1q_u32(o, vaddq_u32(x, vld1q_u32(i))); vst1q_u32(o + 4, vaddq_u32(y, vld1q_u32(i + 4)));
    static const uint32_t want[8] = {0xba7816bf,0x8f01cfea,0x414140de,0x5dae2223,0xb00361a3,0x96177a9c,0xb410ff61,0xf20015ad}; CHECK("sha256", !memcmp(o, want, 32));
    uint32_t h[4] = {0x67452301,0xEFCDAB89,0x98BADCFE,0x10325476}, e = 0xC3D2E1F0, c[4] = {0x5A827999,0x6ED9EBA1,0x8F1BBCDC,0xCA62C1D6}; x = vld1q_u32(h); memcpy(m, w, sizeof m);
    for (int r = 0; r < 20; r++) { uint32x4_t t = vaddq_u32(m[0], vdupq_n_u32(c[r / 5])); uint32_t n = vsha1h_u32(vgetq_lane_u32(x, 0)); x = r < 5 ? vsha1cq_u32(x, e, t) : r >= 10 && r < 15 ? vsha1mq_u32(x, e, t) : vsha1pq_u32(x, e, t); e = n;
        uint32x4_t q = vsha1su1q_u32(vsha1su0q_u32(m[0], m[1], m[2]), m[3]); m[0] = m[1]; m[1] = m[2]; m[2] = m[3]; m[3] = q; }
    vst1q_u32(o, vaddq_u32(x, vld1q_u32(h))); o[4] = e + 0xC3D2E1F0; static const uint32_t w1[5] = {0xa9993e36,0x4706816a,0xba3e2571,0x7850c26c,0x9cd0d89d}; CHECK("sha1", !memcmp(o, w1, 20));
}
static uint8_t sub(uint8_t v) { return vgetq_lane_u8(vaeseq_u8(vdupq_n_u8(v), vdupq_n_u8(0)), 0); }
static void aes(void)                                           /* FIPS 197, appendix C.1 */
{
    uint8_t k[176], p[16], o[16], rc = 1; static const uint8_t want[16] = {0x69,0xc4,0xe0,0xd8,0x6a,0x7b,0x04,0x30,0xd8,0xcd,0xb7,0x80,0x70,0xb4,0xc5,0x5a};
    for (int i = 0; i < 16; i++) { k[i] = (uint8_t)i; p[i] = (uint8_t)(i * 17); }
    for (int i = 16; i < 176; i += 4) { uint8_t t[4]; memcpy(t, k + i - 4, 4); if (!(i & 15)) { uint8_t z = t[0]; t[0] = sub(t[1]) ^ rc; t[1] = sub(t[2]); t[2] = sub(t[3]); t[3] = sub(z); rc = (uint8_t)(rc << 1 ^ (rc >> 7) * 27); } for (int j = 0; j < 4; j++) k[i + j] = k[i + j - 16] ^ t[j]; }
    uint8x16_t s = vld1q_u8(p); for (int r = 0; r < 9; r++) s = vaesmcq_u8(vaeseq_u8(s, vld1q_u8(k + 16 * r)));
    s = veorq_u8(vaeseq_u8(s, vld1q_u8(k + 144)), vld1q_u8(k + 160)); vst1q_u8(o, s); CHECK("aes", !memcmp(o, want, 16));
    s = vaesdq_u8(s, vld1q_u8(k + 160)); for (int r = 9; r > 0; r--) s = vaesdq_u8(vaesimcq_u8(s), vaesimcq_u8(vld1q_u8(k + 16 * r)));
    vst1q_u8(o, veorq_u8(s, vld1q_u8(k))); CHECK("aes back", !memcmp(o, p, 16));
}
static int32_t sat(__int128 v, int n) { __int128 m = ((__int128)1 << (n - 1)) - 1; return (int32_t)(v > m ? m : v < -m - 1 ? -m - 1 : v); }
static void sums(void)
{
    for (int r = 0; r < 20000; r++) {
        uint64_t q[6]; for (int i = 0; i < 6; i++) q[i] = rnd() % 7 ? rnd() : 0x7fff80007fff8000ull ^ (rnd() & 0xffff0000ffffull);
        uint8_t a[16], b[16]; int16_t h[8], f[8], g[8], hr[8]; int32_t w[4], x[4], y[4], wr[4]; memcpy(a, q, 16); memcpy(b, q + 2, 16); memcpy(h, q, 16); memcpy(f, q + 2, 16); memcpy(g, q + 4, 16); memcpy(w, q, 16); memcpy(x, q + 2, 16); memcpy(y, q + 4, 16);
        uint32_t u[4], v[4], l[4]; vst1q_u32(u, vdotq_u32(vld1q_u32((uint32_t *)y), vld1q_u8(a), vld1q_u8(b))); vst1q_s32((int32_t *)v, vdotq_s32(vld1q_s32(y), vld1q_s8((int8_t *)a), vld1q_s8((int8_t *)b))); vst1q_u32(l, vdotq_laneq_u32(vld1q_u32((uint32_t *)y), vld1q_u8(a), vld1q_u8(b), 3));
        for (int i = 0; i < 4; i++) { uint32_t s = (uint32_t)y[i], t = s, z = s; for (int j = 0; j < 4; j++) { s += (uint32_t)a[4 * i + j] * b[4 * i + j]; t += (uint32_t)((int8_t)a[4 * i + j] * (int8_t)b[4 * i + j]); z += (uint32_t)a[4 * i + j] * b[12 + j]; } CHECK("udot", s == u[i]); CHECK("sdot", t == v[i]); CHECK("udot lane", z == l[i]); }
        vst1q_s16(hr, vqrdmlahq_s16(vld1q_s16(h), vld1q_s16(f), vld1q_s16(g))); for (int i = 0; i < 8; i++) CHECK("sqrdmlah 16", hr[i] == sat((((__int128)h[i] << 16) + 2 * (__int128)f[i] * g[i] + (1 << 15)) >> 16, 16));
        vst1q_s32(wr, vqrdmlshq_s32(vld1q_s32(w), vld1q_s32(x), vld1q_s32(y))); for (int i = 0; i < 4; i++) CHECK("sqrdmlsh 32", wr[i] == sat((((__int128)w[i] << 32) - 2 * (__int128)x[i] * y[i] + (1ll << 31)) >> 32, 32));
        unsigned __int128 c = 0, got; for (int i = 0; i < 64; i++) if (q[1] >> i & 1) c ^= (unsigned __int128)q[0] << i; poly128_t pp = vmull_p64(q[0], q[1]); memcpy(&got, &pp, 16); CHECK("pmull", c == got);
        uint32_t s = (uint32_t)q[2], t = s; uint64_t d = q[3]; for (int i = 0; i < 64; i++) { t = t >> 1 ^ (((t ^ (uint32_t)(d >> i)) & 1) ? 0xEDB88320u : 0); } CHECK("crc32x", __crc32d(s, d) == t);
    }
}
static uint64_t shared, sets, low; static void *many(void *v) { uint64_t one = 1, o; for (int i = 0; i < 400000; i++) { __asm__ volatile("ldadd %1,%0,[%2]" : "=r"(o) : "r"(one), "r"(&shared) : "memory");
    uint64_t was = __atomic_load_n(&sets, __ATOMIC_RELAXED), e; do { e = was; __asm__ volatile("casal %0,%1,[%2]" : "+r"(was) : "r"(e + 3), "r"(&sets) : "memory"); } while (was != e); uint32_t b = 1u << (i & 31), z; __asm__ volatile("ldseta %w1,%w0,[%2]\n ldclrl %w1,%w0,[%2]" : "=&r"(z) : "r"(b), "r"(&low) : "memory"); } return v; }
static void atomics(void)
{
    pthread_t p[8]; for (int k = 0; k < 8; k++) pthread_create(&p[k], 0, many, 0); for (int k = 0; k < 8; k++) pthread_join(p[k], 0);
    CHECK("ldadd in 8 threads", shared == 3200000); CHECK("cas in 8 threads", sets == 9600000);
    for (int r = 0; r < 20000; r++) { uint64_t m = rnd(), a = rnd(), w = m, o, t;
#define OP(s, want) m = w; __asm__ volatile(s " %1,%0,[%2]" : "=&r"(o) : "r"(a), "r"(&m) : "memory"); CHECK(s, o == w && m == (uint64_t)(want));
        OP("ldeoral", w ^ a) OP("ldclr", w & ~a) OP("ldsetl", w | a) OP("ldsmax", (int64_t)w > (int64_t)a ? w : a) OP("ldsmina", (int64_t)w < (int64_t)a ? w : a) OP("ldumax", w > a ? w : a) OP("lduminal", w < a ? w : a) OP("swp", a)
        m = w; __asm__ volatile("ldapr %0,[%2]\n ldapur %1,[%2]" : "=&r"(o), "=r"(t) : "r"(&m) : "memory"); CHECK("ldapr", o == w && t == w); __asm__ volatile("stlur %0,[%1]" :: "r"(a), "r"(&m) : "memory"); CHECK("stlur", m == a); __asm__ volatile("ldapursw %0,[%1,#4]" : "=r"(o) : "r"(&m)); CHECK("ldapursw", o == (uint64_t)(int64_t)(int32_t)(m >> 32)); }
}
int main(void)
{
    static const char *n[] = {"armv8_1_atomics","armv8_crc32","arm.FEAT_LSE","arm.FEAT_RDM","arm.FEAT_DotProd","arm.FEAT_LRCPC","arm.FEAT_LRCPC2","arm.FEAT_AES","arm.FEAT_PMULL","arm.FEAT_SHA1","arm.FEAT_SHA256"};
    for (unsigned k = 0; k < sizeof n / sizeof *n; k++) { char s[64]; int v = 0; size_t l = sizeof v; snprintf(s, sizeof s, "hw.optional.%s", n[k]); if (sysctlbyname(s, &v, &l, 0, 0) || v != 1) { printf("not told: %s\n", n[k]); bad = 1; } }
    sha(); aes(); sums(); atomics(); puts(bad ? "WRONG" : "all right"); return bad;
}

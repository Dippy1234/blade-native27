/*
 * The page checks' SHA-256 by the processor's own instructions. Included by ubc_subr.c in front of cs_digest (tools/root_mount.py).
 * Only whole 64-byte blocks up to 16 KB, which every full page is; the caller does the rest as before. The first use compares it with Apple's code
 * on several lengths: one wrong bit, or a processor without these instructions, and it is never used. Only with the boot-arg blade-sha=1, and never in Diagnose Mode (-v).
 */
extern void blade_sha_kernel(uint32_t state[8], const uint8_t *at, unsigned long blocks);
static uint32_t blade_sha_state;                        /* 0: not looked at yet, 1: good, 2: not used, 3: being compared */

static void
blade_sha_run(uint32_t state[8], const uint8_t *at, size_t blocks)
{
	while (blocks) {
		const size_t part = blocks < 64 ? blocks : 64;          /* 4 KB, some 4 us, without preemption */
		(void)*(const volatile uint8_t *)at;                    /* there before nothing may wait any more */
		(void)*(const volatile uint8_t *)(at + part * 64 - 1);
		disable_preemption();
		blade_sha_kernel(state, at, part);
		enable_preemption();
		at += part * 64;
		blocks -= part;
	}
}

static void
blade_sha_whole(const void *data, size_t size, uint8_t digest[32])
{
	uint32_t state[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	uint8_t end[64] = { 0x80 };

	blade_sha_run(state, data, size / 64);
	for (int i = 0; i < 8; i++) {
		end[63 - i] = (uint8_t)((uint64_t)size * 8 >> (8 * i));
	}
	blade_sha_run(state, end, 1);
	for (int i = 0; i < 8; i++) {
		state[i] = __builtin_bswap32(state[i]);
	}
	memcpy(digest, state, 32);
}

static bool
blade_sha_check(void)
{
	static const uint16_t sizes[] = { 0, 64, 128, 1024, 4032, 4096 };
	uint32_t wanted = 0;
	char word[8];
	static uint8_t data[4096];      /* no allocation: the caller may hold a lock of the memory system */
	uint8_t ours[32], apples[32];
	bool good = true;
	SHA256_CTX ctx;

	PE_parse_boot_argn("blade-sha", &wanted, sizeof(wanted));
	if (!wanted || PE_parse_boot_argn("-v", word, sizeof(word)) || !(cpuid_leaf7_features() & CPUID_LEAF7_FEATURE_SHA) || !(cpuid_features() & CPUID_FEATURE_SSE4_1)) {
		return false;
	}
	for (uint32_t i = 0, x = 0x9e3779b9; i < 4096; i++, x = x * 1664525 + 1013904223) {
		data[i] = (uint8_t)(x >> 24);
	}
	for (uint32_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
		SHA256_Init(&ctx);
		SHA256_Update(&ctx, data, sizes[i]);
		SHA256_Final(apples, &ctx);
		blade_sha_whole(data, sizes[i], ours);
		good = good && bcmp(ours, apples, sizeof(ours)) == 0;
	}
	printf("blade-sha: page checks by the processor's SHA instructions: %s\n", good ? "on" : "WRONG RESULT, not used");
	return good;
}

/* True: digest is done. */
static bool
blade_sha_page(uint8_t type, const void *data, size_t size, void *digest)
{
	if ((type != CS_HASHTYPE_SHA256 && type != CS_HASHTYPE_SHA256_TRUNCATED) || size == 0 || (size & 63) || size > 16384) {
		return false;
	}
	uint32_t state = os_atomic_load(&blade_sha_state, acquire);
	if (__improbable(state == 0)) {
		if (!os_atomic_cmpxchg(&blade_sha_state, 0, 3, acquire)) {
			return false;                           /* another processor compares: this page the old way */
		}
		state = blade_sha_check() ? 1 : 2;
		os_atomic_store(&blade_sha_state, state, release);
	}
	if (state != 1) {
		return false;
	}
	blade_sha_whole(data, size, digest);
	return true;
}

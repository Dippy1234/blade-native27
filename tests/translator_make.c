// translator_make PROGRAM OUT: the Intel slice that rootprobe/translator_make.h makes for an ARM program. Without OUT it only says the result.
// translator_make --damage PROGRAM: thousands of damaged copies; with -fsanitize=address nothing may be read or written outside.
#include "../rootprobe/translator_make.h"
#include <CommonCrypto/CommonDigest.h>
#include <stdio.h>
#include <stdlib.h>
struct file { const uint8_t *p; uint64_t n; };
static int rd(void *c, uint64_t at, void *to, uint32_t n) { struct file *f = c; if (at > f->n || n > f->n - at) return 1; memcpy(to, f->p + at, n); return 0; }
static void s256(const void *d, uint64_t n, uint8_t o[32]) { CC_SHA256(d, (CC_LONG)n, o); }
static int s384(const void *d, uint64_t n, uint8_t o[48]) { CC_SHA384(d, (CC_LONG)n, o); return 0; }
static void *al(uint64_t n) { return calloc(1, n); }
static void fr(void *p, uint64_t n) { (void)n; free(p); }
int main(int argc, char **v)
{
	const int damage = argc > 2 && !strcmp(v[1], "--damage"); FILE *f = fopen(v[1 + damage], "rb"); struct file a; struct btm_result r; uint64_t at, z; uint64_t n;
	if (!f) return 3; fseek(f, 0, SEEK_END); const uint64_t size = ftell(f); rewind(f); uint8_t *b = malloc(size), *o; uint64_t cap;
	if (size < 4096 || fread(b, 1, size, f) != size || !btm_pick(b, size, &at, &z)) { printf("no ARM code\n"); return 2; }
	a.p = b; a.n = size; struct btm_io io = {&a, rd, s256, al, fr, at, z, s384}; int e; a.p = b + at;
	if (damage) {
		int bad = 0; const uint32_t cmds = 32 + btm_g32(a.p + 20); uint32_t sat = 0, sn = 0; srand(5);
		for (uint32_t at = 32; at < cmds; at += btm_g32(a.p + at + 4)) if (btm_g32(a.p + at) == 0x1d) { sat = btm_g32(a.p + at + 8); sn = btm_g32(a.p + at + 12); }
		for (int i = 0; i < 1500; i++) { uint8_t *q = (uint8_t *)a.p + (i & 1 ? rand() % cmds : sat + rand() % (sn < 6000 ? sn : 6000)), was = *q; *q = i & 2 ? (uint8_t)rand() : was ^ 1 << rand() % 8; a.p = b; const int no = btm_make(&io, &o, &cap, &n, &r); a.p = b + at; bad += no != 0; if (!no) fr(o, cap); *q = was; }
		printf("%d of 1500 damaged copies refused, nothing outside\n", bad); return 0;
	}
	a.p = b;
	uint8_t *pack; uint64_t pn; const uint8_t *from;
	if ((e = btm_make_pack(&io, b, size, "usr/bin/x", 9, &pack, &pn))) { printf("refused %d\n", e); return 1; }
	const struct blade_tf_entry *t = blade_tf_find(pack, 1, "usr/bin/x", 9); if (!t) return 4;
	if ((e = btm_make(&io, &o, &cap, &n, &r))) { printf("refused %d\n", e); return 1; }
	if (argc > 2) { FILE *g = fopen(v[2], "wb"); fwrite(o, 1, n, g); fclose(g); }
	if (blade_tf_size(t) != BLADE_TF_SLICE + n || blade_tf_run(pack, t, BLADE_TF_SLICE, &from) != n || memcmp(from, o, n) || t->arm_at != at) return 5;
	printf("made %llu bytes, signature at %u\n", (unsigned long long)n, r.signature_at); return 0;
}

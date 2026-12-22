/* The chip's VP9 decoder against Safari's own (libvpx). VP9 leaves no freedom: every pixel must be equal.
 * vp9-check CLIP REFERENCE LIBRARY [most]   CLIP: packets, each after its size (4 bytes); REFERENCE: Safari's pictures, NV12, one after another
 * (build/safari-test/video/makevp9.html and refvp9.html). macOS has no VP9 decoder for ordinary programs (-12906). */
#include "decode.h"
#include "vp9.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static uint8_t *next(FILE *f, uint32_t *n) { if (fread(n, 4, 1, f) != 1 || !*n || *n > 64u << 20) return NULL; uint8_t *p = malloc(*n); if (fread(p, 1, *n, f) != *n) { free(p); return NULL; } return p; }
int main(int c, char **v)
{
	setenv("ANV_DEBUG", "video-decode", 1);
	if (c < 4) return 2;
	const uint32_t most = c > 4 ? (uint32_t)atoi(v[4]) : 100000;
	FILE *f = fopen(v[1], "rb"), *g = fopen(v[2], "rb"); uint32_t size; uint8_t *p = f && g ? next(f, &size) : NULL;
	if (!p) { puts("vp9-check: FAIL: no clip"); return 1; }
	puts("vp9-check: next, open the chip's decoder"); fflush(stdout);
	struct blade_decoder *b = blade_decoder_open(v[3]);
	if (!b || *blade_decoder_error(b)) { printf("vp9-check: FAIL: %s\n", b ? blade_decoder_error(b) : "memory"); return 1; }
	uint32_t i = 0, wrong = 0; double chip = 0; uint8_t *want = NULL;
	for (; p && i < most; i++, free(p), p = next(f, &size)) {
		struct blade_picture o = {0}; bool shown = false; const double t = now();
		if (i < 2) { printf("vp9-check: next, picture %u\n", i); fflush(stdout); }
		if (!blade_decoder_vp9(b, p, size, &o, &shown)) { printf("vp9-check: FAIL: picture %u: %s\n", i, blade_decoder_error(b)); return 1; }
		chip += now() - t;
		if (!shown) { printf("vp9-check: FAIL: nothing shown for %u\n", i); return 1; }
		const uint32_t cw = (o.width + 1) / 2 * 2, ch = (o.height + 1) / 2; const size_t luma = (size_t)o.width * o.height, all = luma + (size_t)cw * ch;
		if (!(want = realloc(want, all)) || fread(want, 1, all, g) != all) { printf("vp9-check: FAIL: no reference for %u\n", i); return 1; }
		uint64_t bad = 0; int worst = 0, fx = -1, fy = -1, fp = 0;
		for (int plane = 0; plane < 2; plane++) for (uint32_t y = 0; y < (plane ? ch : o.height); y++) for (uint32_t x = 0; x < (plane ? cw : o.width); x++) {
			const int e = abs((plane ? want[luma + (size_t)y * cw + x] : want[(size_t)y * o.width + x]) - (plane ? o.chroma : o.luma)[y * (size_t)o.pitch + x]);
			if (e) { bad++; if (e > worst) worst = e; if (fx < 0) { fx = (int)x; fy = (int)y; fp = plane; } }
		}
		if (bad || i < 2) printf("vp9-check: picture %u %ux%u: %llu bytes differ, by up to %d%s\n", i, o.width, o.height, bad, worst, bad ? "" : " (equal)");
		if (bad) printf("vp9-check:    first at %d,%d of plane %d\n", fx, fy, fp);
		if (bad && ++wrong == 5) { i++; break; }
	}
	printf("vp9-check: %s: %u pictures, %u wrong; the chip %.2f ms each with the copy\n", i && !wrong ? "PASS" : "FAIL", i, wrong, chip / (i ? i : 1));
	blade_decoder_close(b);
	return !i || wrong;
}

/* The chip's decoder against macOS's own. H.264 leaves no freedom: every pixel must be equal.
 * decode-check make FILE [w h n]   a test clip with Apple's encoder; no graphics work
 * decode-check parse FILE          only our parser; no graphics work
 * decode-check run FILE LIBRARY [most]   decodes with both and compares */
#include "decode.h"
#include "h264.h"
#include <VideoToolbox/VideoToolbox.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static FILE *file; static int written, failed; static CVPixelBufferRef got;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void put(const void *p, uint32_t n) { fwrite(&n, 4, 1, file); fwrite(p, 1, n, file); }
static void encoded(void *a, void *b, OSStatus s, VTEncodeInfoFlags f, CMSampleBufferRef m)
{
	if (s || !m) { failed = (int)s; return; }
	CMFormatDescriptionRef d = CMSampleBufferGetFormatDescription(m);
	if (!written) for (size_t i = 0; i < 2; i++) { const uint8_t *p; size_t n; CMVideoFormatDescriptionGetH264ParameterSetAtIndex(d, i, &p, &n, NULL, NULL); put(p, (uint32_t)n); }
	CMBlockBufferRef k = CMSampleBufferGetDataBuffer(m); size_t n = CMBlockBufferGetDataLength(k); uint8_t *p = malloc(n);
	CMBlockBufferCopyDataBytes(k, 0, n, p); put(p, (uint32_t)n); free(p); written++;
}
static int make(const char *name, int w, int h, int n)
{
	VTCompressionSessionRef s; if (!(file = fopen(name, "wb"))) return 1;
	OSStatus r = VTCompressionSessionCreate(NULL, w, h, kCMVideoCodecType_H264, NULL, NULL, NULL, encoded, NULL, &s);
	if (r) { printf("make: no encoder (%d)\n", (int)r); return 1; }
	VTSessionSetProperty(s, kVTCompressionPropertyKey_ProfileLevel, kVTProfileLevel_H264_High_AutoLevel);
	VTSessionSetProperty(s, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanTrue);
	int every = 25, rate = w * h * 4; CFNumberRef e = CFNumberCreate(NULL, kCFNumberIntType, &every), q = CFNumberCreate(NULL, kCFNumberIntType, &rate);
	VTSessionSetProperty(s, kVTCompressionPropertyKey_MaxKeyFrameInterval, e); VTSessionSetProperty(s, kVTCompressionPropertyKey_AverageBitRate, q);
	for (int i = 0; i < n; i++) {
		CVPixelBufferRef b; CVPixelBufferCreate(NULL, w, h, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &b); CVPixelBufferLockBaseAddress(b, 0);
		uint8_t *y = CVPixelBufferGetBaseAddressOfPlane(b, 0), *c = CVPixelBufferGetBaseAddressOfPlane(b, 1); size_t yp = CVPixelBufferGetBytesPerRowOfPlane(b, 0), cp = CVPixelBufferGetBytesPerRowOfPlane(b, 1);
		for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) { int dx = u - w / 2 - (int)(w / 4 * sin(i / 9.0)), dy = v - h / 2; y[v * yp + u] = dx * dx + dy * dy < h * h / 25 ? 210 : 40 + ((u + 3 * i) / 4 ^ v / 4) % 120 + (u * 7919 + v * 104729 + i * 31) % 9; }
		for (int v = 0; v < h / 2; v++) for (int u = 0; u < w / 2; u++) { c[v * cp + 2 * u] = 128 + 60 * sin((u + i * 2) / 40.0); c[v * cp + 2 * u + 1] = 128 + 60 * cos((v + i) / 30.0); }
		CVPixelBufferUnlockBaseAddress(b, 0);
		if ((r = VTCompressionSessionEncodeFrame(s, b, CMTimeMake(i, 30), CMTimeMake(1, 30), NULL, NULL, NULL))) failed = (int)r;
		CVPixelBufferRelease(b);
	}
	VTCompressionSessionCompleteFrames(s, kCMTimeInvalid); fclose(file);
	printf("make: %d pictures %dx%d, errors %d\n", written, w, h, failed); return failed || written != n;
}
static void decoded(void *a, void *b, OSStatus s, VTDecodeInfoFlags f, CVImageBufferRef i, CMTime t, CMTime u) { if (s) failed = (int)s; got = i ? (CVPixelBufferRef)CFRetain(i) : NULL; }
static uint8_t *get(FILE *f, uint32_t *n) { if (fread(n, 4, 1, f) != 1 || *n > 64u << 20) return NULL; uint8_t *p = malloc(*n + 1); if (fread(p, 1, *n, f) != *n) { free(p); return NULL; } return p; }
int main(int c, char **v)
{
	setenv("ANV_DEBUG", "video-decode", 1);  /* before macOS's decoder loads Metal and with it the same library */
	if (c > 2 && !strcmp(v[1], "make")) return make(v[2], c > 5 ? atoi(v[3]) : 640, c > 5 ? atoi(v[4]) : 368, c > 5 ? atoi(v[5]) : 60);
	if (c < 3) return 2;
	FILE *f = fopen(v[2], "rb"); uint32_t n[2]; uint8_t *set[2]; if (!f || !(set[0] = get(f, &n[0])) || !(set[1] = get(f, &n[1]))) { puts("no clip"); return 1; }
	static struct h264 h;
	if (!strcmp(v[1], "parse")) {
		if (!h264_sps_read(&h, set[0], n[0]) || !h264_pps_read(&h, set[1], n[1])) { puts("parse: headers refused"); return 1; }
		const struct h264_sps *q = &h.sps[set[1] ? h.pps[0].s.seq_parameter_set_id : 0]; printf("parse: %ux%u profile %d refs %d order type %d\n", q->width, q->height, q->s.profile_idc, q->s.max_num_ref_frames, q->s.pic_order_cnt_type);
		uint8_t *p; uint32_t size, i = 0;
		while ((p = get(f, &size))) { struct h264_slice s; uint32_t at = 0, k = 0;
			while (at + 4 <= size) { uint32_t z = p[at] << 24 | p[at + 1] << 16 | p[at + 2] << 8 | p[at + 3]; at += 4; if (z > size - at) return 1; int t = p[at] & 31;
				if (t == 1 || t == 5) { if (!h264_slice_read(&h, p + at, z, &s)) { printf("parse: picture %u slice %u refused\n", i, k); return 1; } if (!k++) h264_begin(&h, &s); } at += z; }
			int held = 0; for (int r = 0; r < 17; r++) held += h.ref[r].used;
			if (i < 12) printf("  %u: %s%c num %u order %d refs %d slices %u%s\n", i, s.idr ? "IDR " : "", "PBI"[s.type], s.frame_num, h.poc[0], held, k, s.ref_idc ? " kept" : ""); h264_end(&h, &s, 0); free(p); i++; }
		printf("parse: %u pictures, all read\n", i); return 0;
	}
	if (c < 4) return 2;
	const uint32_t most = c > 4 ? (uint32_t)atoi(v[4]) : 1000; const uint8_t *sets[2] = {set[0], set[1]}; const size_t sizes[2] = {n[0], n[1]};
	CMVideoFormatDescriptionRef d; VTDecompressionSessionRef s; VTDecompressionOutputCallbackRecord cb = {decoded, NULL}; int fmt = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	CFNumberRef fn = CFNumberCreate(NULL, kCFNumberIntType, &fmt); const void *k = kCVPixelBufferPixelFormatTypeKey, *val = fn; CFDictionaryRef want = CFDictionaryCreate(NULL, &k, &val, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, sets, sizes, 4, &d) || VTDecompressionSessionCreate(NULL, d, NULL, want, &cb, &s)) { puts("decode-check: macOS's decoder does not start"); return 1; }
	puts("decode-check: next, open the chip's decoder"); fflush(stdout);
	struct blade_decoder *b = blade_decoder_open(v[3]);
	if (!b || *blade_decoder_error(b) || !blade_decoder_headers(b, set[0], n[0]) || !blade_decoder_headers(b, set[1], n[1])) { printf("decode-check: FAIL: %s\n", b ? blade_decoder_error(b) : "memory"); return 1; }
	uint8_t *p; uint32_t size, i = 0, wrong = 0; double chip = 0, apple = 0;
	for (; i < most && (p = get(f, &size)); i++, free(p)) {
		struct blade_picture o; double t = now();
		if (i < 2) { printf("decode-check: next, picture %u\n", i); fflush(stdout); }
		if (!blade_decoder_picture(b, p, size, 4, &o)) { printf("decode-check: FAIL: picture %u: %s\n", i, blade_decoder_error(b)); return 1; }
		chip += now() - t; t = now();
		CMBlockBufferRef kb; CMSampleBufferRef sb; size_t sz = size;
		CMBlockBufferCreateWithMemoryBlock(NULL, p, size, kCFAllocatorNull, NULL, 0, size, 0, &kb); CMSampleBufferCreateReady(NULL, kb, d, 1, 0, NULL, 1, &sz, &sb);
		got = NULL; OSStatus r = VTDecompressionSessionDecodeFrame(s, sb, 0, NULL, NULL); VTDecompressionSessionWaitForAsynchronousFrames(s); apple += now() - t; CFRelease(sb); CFRelease(kb);
		if (r || !got) { printf("decode-check: macOS's decoder gave nothing for %u (%d)\n", i, (int)r); return 1; }
		CVPixelBufferLockBaseAddress(got, 1); uint64_t bad = 0; int worst = 0, fx = -1, fy = -1;
		for (int plane = 0; plane < 2; plane++) { const uint8_t *a = CVPixelBufferGetBaseAddressOfPlane(got, plane), *m = plane ? o.chroma : o.luma; size_t ap = CVPixelBufferGetBytesPerRowOfPlane(got, plane);
			for (uint32_t y = 0; y < o.height >> plane; y++) for (uint32_t x = 0; x < o.width; x++) { int e = abs(a[y * ap + x] - m[y * (size_t)o.pitch + x]); if (e) { bad++; if (e > worst) worst = e; if (fx < 0) { fx = (int)x; fy = (int)y; } } } }
		if (bad || i < 3) printf("decode-check: picture %u %ux%u: %llu bytes differ, by up to %d%s\n", i, o.width, o.height, bad, worst, bad ? "" : " (equal)"); if (bad) printf("   first at %d,%d\n", fx, fy);
		CVPixelBufferUnlockBaseAddress(got, 1); CVPixelBufferRelease(got); if (bad && ++wrong == 5) { i++; break; }
	}
	printf("decode-check: %s: %u pictures, %u wrong; the chip %.2f ms each with the copy, macOS's decoder %.2f ms\n", i && !wrong ? "PASS" : "FAIL", i, wrong, chip / (i ? i : 1), apple / (i ? i : 1));
	blade_decoder_close(b); return !i || wrong;
}

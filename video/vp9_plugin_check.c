/* A VP9 clip through VideoToolbox as Safari does it, with our decoder offered, against Safari's own pictures.
 * vp9-plugin-check CLIP REFERENCE LIBRARY [other]   other: a second decoder is offered first and one after, as Safari does with its own; ours must be asked first */
#include "vp9.h"
#include <VideoToolbox/VideoToolbox.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
extern OSStatus VTRegisterVideoDecoder(CMVideoCodecType, void *);
static FILE *ref; static int shown, errors, wrong, others;
static OSStatus other(CMVideoCodecType k, CFAllocatorRef a, void **out) { if (!others++) puts("vp9-plugin-check: the other decoder was asked"); return kVTVideoDecoderNotAvailableNowErr; }
static void done(void *a, void *b, OSStatus s, VTDecodeInfoFlags f, CVImageBufferRef i, CMTime t, CMTime u)
{
	if (s || !i) { if (!errors++) printf("vp9-plugin-check: picture %ld: error %d\n", (long)(intptr_t)b, (int)s); return; }
	CVPixelBufferLockBaseAddress(i, 1); shown++; int bad = 0; static uint8_t row[8192];
	const size_t w = CVPixelBufferGetWidth(i), h = CVPixelBufferGetHeight(i);
	for (int p = 0; p < 2; p++) { const uint8_t *m = CVPixelBufferGetBaseAddressOfPlane(i, p); const size_t n = CVPixelBufferGetBytesPerRowOfPlane(i, p), wide = p ? (w + 1) / 2 * 2 : w, high = p ? (h + 1) / 2 : h;
		for (size_t y = 0; y < high; y++) if (fread(row, 1, wide, ref) != wide || memcmp(row, m + y * n, wide)) bad = 1; }
	CVPixelBufferUnlockBaseAddress(i, 1); wrong += bad;
}
static uint8_t *next(FILE *f, uint32_t *n) { if (fread(n, 4, 1, f) != 1 || !*n || *n > 64u << 20) return NULL; uint8_t *p = malloc(*n); if (fread(p, 1, *n, f) != *n) { free(p); return NULL; } return p; }
int main(int c, char **v)
{
	FILE *f = c > 3 ? fopen(v[1], "rb") : NULL; ref = c > 3 ? fopen(v[2], "rb") : NULL;
	uint32_t size; uint8_t *p = f && ref ? next(f, &size) : NULL; static struct vp9 state; struct vp9_frame first;
	if (!p || !vp9_read(&state, p, size, &first) || !first.key) { puts("vp9-plugin-check: FAIL: no clip"); return 2; }
	(void)VTIsHardwareDecodeSupported(kCMVideoCodecType_H264);
	VTRegisterSupplementalVideoDecoderIfAvailable(kCMVideoCodecType_VP9);     /* as Safari does: until then macOS asks no decoder at all for VP9 */
	if (getenv("BLADE_BOX") && !dlopen(getenv("BLADE_BOX"), RTLD_NOW)) { printf("vp9-plugin-check: FAIL: %s\n", dlerror()); return 1; }
	if (c > 4) printf("vp9-plugin-check: other offered before (%d)\n", (int)VTRegisterVideoDecoder(kCMVideoCodecType_VP9, (void *)other));
	void *m = dlopen(v[3], RTLD_NOW); OSStatus (*offer)(void) = m ? (OSStatus (*)(void))dlsym(m, "BladeVideo_Register") : NULL;
	if (!offer) { printf("vp9-plugin-check: FAIL: %s\n", dlerror()); return 1; }
	offer();
	if (c > 4) printf("vp9-plugin-check: other offered after (%d)\n", (int)VTRegisterVideoDecoder(kCMVideoCodecType_VP9, (void *)other));
	printf("vp9-plugin-check: hardware VP9 offered: %s\n", VTIsHardwareDecodeSupported(kCMVideoCodecType_VP9) ? "yes" : "no");
	const uint8_t box[12] = {1, 0, 0, 0, getenv("BLADE_DEEP") ? 2 : 0, 41, (getenv("BLADE_DEEP") ? 10 : 8) << 4 | 1 << 1 | first.colour.flags.color_range, 2, 2, 2, 0, 0};
	CFDataRef bd = CFDataCreate(NULL, box, 12); const void *ak = CFSTR("vpcC"), *av = bd;
	CFDictionaryRef atoms = CFDictionaryCreate(NULL, &ak, &av, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void *ek = kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms, *ev = atoms;
	CFDictionaryRef more = CFDictionaryCreate(NULL, &ek, &ev, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	int fmt = first.colour.flags.color_range ? kCVPixelFormatType_420YpCbCr8BiPlanarFullRange : kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	CFNumberRef fn = CFNumberCreate(NULL, kCFNumberIntType, &fmt); const void *k = kCVPixelBufferPixelFormatTypeKey, *val = fn;
	CFDictionaryRef want = CFDictionaryCreate(NULL, &k, &val, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CMVideoFormatDescriptionRef d; VTDecompressionSessionRef s = NULL; VTDecompressionOutputCallbackRecord cb = {done, NULL};
	OSStatus r = CMVideoFormatDescriptionCreate(NULL, kCMVideoCodecType_VP9, (int32_t)first.width, (int32_t)first.height, more, &d);
	if (!r) r = VTDecompressionSessionCreate(NULL, d, NULL, want, &cb, &s);
	if (r) { printf("vp9-plugin-check: FAIL: no decoder starts (%d)\n", (int)r); return 1; }
	CFTypeRef hw = NULL; VTSessionCopyProperty(s, kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder, NULL, &hw);
	printf("vp9-plugin-check: decoded by %s\n", hw == kCFBooleanTrue ? "THE CHIP" : "the processor"); fflush(stdout);
	struct timespec a, z; clock_gettime(CLOCK_MONOTONIC, &a); long i = 0;
	for (; p; free(p), p = next(f, &size), i++) {
		CMBlockBufferRef kb; CMSampleBufferRef sb; size_t sz = size;
		CMBlockBufferCreateWithMemoryBlock(NULL, NULL, size, NULL, NULL, 0, size, kCMBlockBufferAssureMemoryNowFlag, &kb); CMBlockBufferReplaceDataBytes(p, kb, 0, size);
		CMSampleBufferCreateReady(NULL, kb, d, 1, 0, NULL, 1, &sz, &sb); r = VTDecompressionSessionDecodeFrame(s, sb, 0, (void *)(intptr_t)i, NULL); CFRelease(sb); CFRelease(kb);
		if (r) { printf("vp9-plugin-check: FAIL: picture %ld refused (%d)\n", i, (int)r); return 1; }
	}
	VTDecompressionSessionWaitForAsynchronousFrames(s); clock_gettime(CLOCK_MONOTONIC, &z);
	const bool good = shown == i && i && !errors && !wrong && hw == kCFBooleanTrue;
	printf("vp9-plugin-check: %s: %d of %ld pictures, %d errors, %d wrong, %.2f ms each with the comparison\n", good ? "PASS" : "FAIL", shown, i, errors, wrong, ((z.tv_sec - a.tv_sec) * 1e3 + (z.tv_nsec - a.tv_nsec) / 1e6) / (i ? i : 1));
	VTDecompressionSessionInvalidate(s); return !good;
}

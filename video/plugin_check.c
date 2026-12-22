/* A clip through VideoToolbox as any program does it, with or without our plug-in. Prints who decoded and a sum of all pictures.
 * plugin-check FILE [folder with BladeVideo.bundle, or "" and the file of the plug-in] */
#include <VideoToolbox/VideoToolbox.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
extern OSStatus VTRegisterVideoDecoderBundleDirectory(CFURLRef);
extern OSStatus VTRegisterVideoDecoderWithInfo(CMVideoCodecType, CFDictionaryRef, void *);
static uint64_t sum = 1469598103934665603ull; static int shown, errors, surfaces;
static void done(void *a, void *b, OSStatus s, VTDecodeInfoFlags f, CVImageBufferRef i, CMTime t, CMTime u)
{
	if (s || !i) { if (!errors++) printf("plugin-check: picture %ld: error %d\n", (long)(intptr_t)b, (int)s); return; }
	CVPixelBufferLockBaseAddress(i, 1); shown++; surfaces += CVPixelBufferGetIOSurface(i) != NULL;
	for (int p = 0; p < 2; p++) { const uint8_t *m = CVPixelBufferGetBaseAddressOfPlane(i, p); size_t n = CVPixelBufferGetBytesPerRowOfPlane(i, p), w = CVPixelBufferGetWidth(i), h = CVPixelBufferGetHeightOfPlane(i, p);
		for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) sum = (sum ^ m[y * n + x]) * 1099511628211ull; }
	CVPixelBufferUnlockBaseAddress(i, 1);
}
static uint8_t *get(FILE *f, uint32_t *n) { if (fread(n, 4, 1, f) != 1 || *n > 64u << 20) return NULL; uint8_t *p = malloc(*n + 1); if (fread(p, 1, *n, f) != *n) { free(p); return NULL; } return p; }
static CFDictionaryRef info(void)
{
	const int n = 400; CFNumberRef rating = CFNumberCreate(NULL, kCFNumberIntType, &n);
	const void *k[] = {CFSTR("VTRating"), CFSTR("VTIsHardwareAccelerated")}, *v[] = {rating, kCFBooleanTrue};
	return CFDictionaryCreate(NULL, k, v, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}
int main(int c, char **v)
{
	FILE *f = c > 1 ? fopen(v[1], "rb") : NULL; uint32_t n[2]; uint8_t *set[2]; if (!f || !(set[0] = get(f, &n[0])) || !(set[1] = get(f, &n[1]))) return 2;
	if (getenv("BLADE_BOX")) {                /* Safari's rules from here on (video/safari_box.c); macOS's video system is awake by then, as in Safari */
		(void)VTIsHardwareDecodeSupported(kCMVideoCodecType_H264); (void)VTIsHardwareDecodeSupported(kCMVideoCodecType_HEVC);
		if (!dlopen(getenv("BLADE_BOX"), RTLD_NOW)) { printf("plugin-check: FAIL: %s\n", dlerror()); return 1; } }
	if (c > 3) {                              /* the plug-in's file itself: decode in this program instead of macOS's helper */
		void *m = dlopen(v[3], RTLD_NOW), *make = m ? dlsym(m, "BladeVideo_CreateInstance") : NULL, *all = m ? dlsym(m, "BladeVideo_Register") : NULL;
		if (all && strstr(v[3], ".dylib")) { printf("plugin-check: offered by the library itself (%d)\n", (int)((OSStatus (*)(void))all)()); goto ready; }
		if (!make) { printf("plugin-check: FAIL: %s\n", dlerror()); return 1; }
		printf("plugin-check: plug-in given to macOS for this program (%d)\n", (int)VTRegisterVideoDecoderWithInfo(kCMVideoCodecType_H264, info(), make));
		ready:; }
	if (c > 2 && *v[2] && c < 4) { CFURLRef u = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)v[2], strlen(v[2]), true); OSStatus r = VTRegisterVideoDecoderBundleDirectory(u); printf("plugin-check: folder given to macOS (%d)\n", (int)r); }
	printf("plugin-check: hardware H.264 offered: %s\n", VTIsHardwareDecodeSupported(kCMVideoCodecType_H264) ? "yes" : "no");
	const uint8_t *sets[2] = {set[0], set[1]}; const size_t sizes[2] = {n[0], n[1]}; CMVideoFormatDescriptionRef d; VTDecompressionSessionRef s; VTDecompressionOutputCallbackRecord cb = {done, NULL};
	int fmt = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange; CFNumberRef fn = CFNumberCreate(NULL, kCFNumberIntType, &fmt); const void *k = kCVPixelBufferPixelFormatTypeKey, *val = fn; CFDictionaryRef want = CFDictionaryCreate(NULL, &k, &val, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	OSStatus r = CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, sets, sizes, 4, &d); if (!r) r = VTDecompressionSessionCreate(NULL, d, getenv("PLUGIN_MUST") ? CFDictionaryCreate(NULL, (const void *[]){CFSTR("RequireHardwareAcceleratedVideoDecoder")}, (const void *[]){kCFBooleanTrue}, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks) : NULL, want, &cb, &s); if (r) { printf("plugin-check: FAIL: no session (%d)\n", (int)r); return 1; }
	CFTypeRef hw = NULL; r = VTSessionCopyProperty(s, kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder, NULL, &hw); printf("plugin-check: decoded by %s (%d)\n", hw == kCFBooleanTrue ? "THE CHIP" : "the processor", (int)r); fflush(stdout);
	struct timespec a, z; clock_gettime(CLOCK_MONOTONIC, &a); uint8_t *p; uint32_t size; long i = 0;
	for (; (p = get(f, &size)); i++) { CMBlockBufferRef kb; CMSampleBufferRef sb; size_t sz = size; CMBlockBufferCreateWithMemoryBlock(NULL, NULL, size, NULL, NULL, 0, size, kCMBlockBufferAssureMemoryNowFlag, &kb); CMBlockBufferReplaceDataBytes(p, kb, 0, size); free(p);
		CMSampleBufferCreateReady(NULL, kb, d, 1, 0, NULL, 1, &sz, &sb); r = VTDecompressionSessionDecodeFrame(s, sb, 0, (void *)(intptr_t)i, NULL); if (r) { printf("plugin-check: FAIL: picture %ld refused (%d)\n", i, (int)r); return 1; } CFRelease(sb); CFRelease(kb); }
	VTDecompressionSessionWaitForAsynchronousFrames(s); clock_gettime(CLOCK_MONOTONIC, &z);
	printf("plugin-check: %d of %ld pictures, %d errors, %d in shared memory, %.2f ms each, sum %016llx\n", shown, i, errors, surfaces, ((z.tv_sec - a.tv_sec) * 1e3 + (z.tv_nsec - a.tv_nsec) / 1e6) / (i ? i : 1), sum);
	VTDecompressionSessionInvalidate(s); CFRelease(s); return errors || shown != i;
}

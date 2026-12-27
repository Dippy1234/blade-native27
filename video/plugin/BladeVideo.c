/*
 * A decoder for macOS's VideoToolbox that uses the chip's own video engine (video/decode.c). H.264 and VP9, 8 bits, whole frames.
 * What it cannot do is refused when a session starts, so macOS takes its own decoder. The tables below are not in Apple's public headers;
 * their layout is from WebKit's WebKitVP9Decoder.cpp and Apple's AppleGVAVPXDecoder.bundle.
 */
#include "../decode.h"
#include <VideoToolbox/VideoToolbox.h>
#include <dlfcn.h>
#include <stdatomic.h>
#include <os/log.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct OpaqueCMBaseObject *Object;
typedef struct OpaqueVTVideoDecoder *Decoder;
typedef struct OpaqueVTVideoDecoderSession *Session;
typedef struct OpaqueVTVideoDecoderFrame *Frame;
extern OSStatus CMDerivedObjectCreate(CFAllocatorRef, const void *table, size_t kind, Object *);
extern void *CMBaseObjectGetDerivedStorage(Object);
extern size_t VTVideoDecoderGetClassID(void);
extern CVPixelBufferPoolRef VTDecoderSessionGetPixelBufferPool(Session);
extern OSStatus VTDecoderSessionSetPixelBufferAttributes(Session, CFDictionaryRef);
extern OSStatus VTDecoderSessionEmitDecodedFrame(Session, Frame, OSStatus, VTDecodeInfoFlags, CVImageBufferRef);

struct state {                                             /* made zero by macOS */
	Session session;                                   /* not ours to keep alive */
	struct blade_decoder *chip;
	CMVideoFormatDescriptionRef format;
	CFDictionaryRef attributes;
	pthread_mutex_t lock;
	int length_bytes;
	bool locked, full, vp9;
	uint32_t width, height;
};

static os_log_t log_(void) { static os_log_t l; if (!l) l = os_log_create("local.blade.video", "decoder"); return l; }

/* for tests: BLADE_VIDEO_SAY=1 also prints it */
#define SAY(...) do { if (getenv("BLADE_VIDEO_SAY")) { fprintf(stderr, "BladeVideo: " __VA_ARGS__); fputc('\n', stderr); } } while (0)

static atomic_bool broken;                                 /* the chip failed once: from then on macOS's own decoder, until the program ends */

static const char *library(void)
{
	static char path[1024];
	Dl_info me;
	if (!path[0] && dladdr((void *)library, &me) && me.dli_fname) {        /* .../Contents/MacOS/BladeVideo -> .../Contents/Frameworks/... */
		const char *end = strstr(me.dli_fname, "/MacOS/"), *sub = "/Frameworks";
		if (!end) { end = strrchr(me.dli_fname, '/'); sub = ""; }                  /* beside it, in the graphics driver's Frameworks */
		if (end && (size_t)(end - me.dli_fname) + 40 < sizeof(path)) snprintf(path, sizeof(path), "%.*s%s/libblade_video.dylib", (int)(end - me.dli_fname), me.dli_fname, sub);
	}
	return path;
}

static void stop(struct state *s)
{
	if (s->chip) blade_decoder_close(s->chip);
	if (s->format) CFRelease(s->format);
	if (s->attributes) CFRelease(s->attributes);
	s->chip = NULL; s->format = NULL; s->attributes = NULL; s->session = NULL;
}
static OSStatus invalidate(Object o) { struct state *s = CMBaseObjectGetDerivedStorage(o); if (s->locked) { pthread_mutex_lock(&s->lock); stop(s); pthread_mutex_unlock(&s->lock); } return noErr; }
static void finalize(Object o) { struct state *s = CMBaseObjectGetDerivedStorage(o); stop(s); if (s->locked) pthread_mutex_destroy(&s->lock); s->locked = false; }
static CFStringRef describe(Object o) { (void)o; return CFSTR("Blade H.264 and VP9 decoder (Intel video engine)"); }
static OSStatus property(Object o, CFStringRef key, CFAllocatorRef a, void *out)
{
	(void)o; (void)a;
	if (getenv("BLADE_VIDEO_SAY")) CFShow(key);
	if (!CFEqual(key, kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder)) return kVTPropertyNotSupportedErr;
	*(CFTypeRef *)out = CFRetain(kCFBooleanTrue);
	return noErr;
}

/* Without this list macOS answers "not supported" itself and never asks property(). */
static OSStatus supported(Decoder d, CFDictionaryRef *out)
{
	const void *k[] = {kVTPropertyTypeKey, kVTPropertyReadWriteStatusKey}, *v[] = {kVTPropertyType_Boolean, kVTPropertyReadWriteStatus_ReadOnly};
	const void *name = kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder;
	(void)d;
	CFDictionaryRef one = CFDictionaryCreate(NULL, k, v, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	*out = CFDictionaryCreate(NULL, &name, (const void **)&one, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(one);
	return *out ? noErr : kVTAllocationFailedErr;
}

/* VP9's description: 8 bits, 4:2:0 or not ours. */
static OSStatus headers9(struct state *s, CMVideoFormatDescriptionRef f)
{
	CFDictionaryRef atoms = CMFormatDescriptionGetExtension(f, kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms);
	CFTypeRef box = atoms && CFGetTypeID(atoms) == CFDictionaryGetTypeID() ? CFDictionaryGetValue(atoms, CFSTR("vpcC")) : NULL;
	if (box && CFGetTypeID(box) == CFArrayGetTypeID()) box = CFArrayGetCount(box) ? CFArrayGetValueAtIndex(box, 0) : NULL;
	if (!box || CFGetTypeID(box) != CFDataGetTypeID() || CFDataGetLength(box) < 7) return kVTVideoDecoderUnsupportedDataFormatErr;
	const uint8_t *b = CFDataGetBytePtr(box);          /* version and flags (4), profile, level, bits << 4 | chroma << 1 | full range */
	if (b[4] || b[6] >> 4 != 8 || (b[6] >> 1 & 7) > 1) return kVTVideoDecoderUnsupportedDataFormatErr;
	s->full |= b[6] & 1;
	if (s->format) CFRelease(s->format);
	s->format = (CMVideoFormatDescriptionRef)CFRetain(f);
	return noErr;
}

/* The parameter sets in the format description. */
static OSStatus headers(struct state *s, CMVideoFormatDescriptionRef f)
{
	if (s->vp9) return headers9(s, f);
	size_t count = 0;
	int bytes = 0;
	const uint8_t *p;
	size_t n;
	if (CMVideoFormatDescriptionGetH264ParameterSetAtIndex(f, 0, &p, &n, &count, &bytes) || count < 2 || count > 64) return kVTVideoDecoderUnsupportedDataFormatErr;
	for (size_t i = 0; i < count; i++)
		if (CMVideoFormatDescriptionGetH264ParameterSetAtIndex(f, i, &p, &n, NULL, NULL) || !blade_decoder_headers(s->chip, p, n)) return kVTVideoDecoderUnsupportedDataFormatErr;
	s->length_bytes = bytes;
	if (s->format) CFRelease(s->format);
	s->format = (CMVideoFormatDescriptionRef)CFRetain(f);
	return noErr;
}

static OSStatus attributes(struct state *s, uint32_t width, uint32_t height)
{
	if (s->attributes && s->width == width && s->height == height) return noErr;
	const int32_t format = s->full ? kCVPixelFormatType_420YpCbCr8BiPlanarFullRange : kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, w = (int32_t)width, h = (int32_t)height;
	CFNumberRef fn = CFNumberCreate(NULL, kCFNumberSInt32Type, &format), wn = CFNumberCreate(NULL, kCFNumberSInt32Type, &w), hn = CFNumberCreate(NULL, kCFNumberSInt32Type, &h);
	CFDictionaryRef none = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void *k[] = {kCVPixelBufferPixelFormatTypeKey, kCVPixelBufferWidthKey, kCVPixelBufferHeightKey, kCVPixelBufferIOSurfacePropertiesKey}, *v[] = {fn, wn, hn, none};
	CFDictionaryRef a = CFDictionaryCreate(NULL, k, v, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(fn); CFRelease(wn); CFRelease(hn); CFRelease(none);
	const OSStatus r = VTDecoderSessionSetPixelBufferAttributes(s->session, a);
	if (s->attributes) CFRelease(s->attributes);
	s->attributes = a; s->width = width; s->height = height;
	return r;
}

static OSStatus start(Decoder d, Session session, CMVideoFormatDescriptionRef f)
{
	struct state *s = CMBaseObjectGetDerivedStorage((Object)d);
	if (atomic_load(&broken)) return kVTVideoDecoderNotAvailableNowErr;
	const CMVideoCodecType kind = CMFormatDescriptionGetMediaSubType(f);
	if (!s || (kind != kCMVideoCodecType_H264 && kind != kCMVideoCodecType_VP9)) return kVTVideoDecoderUnsupportedDataFormatErr;
	const CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(f);
	if (size.width < 64 || size.height < 64 || size.width > 4096 || size.height > 4096) return kVTVideoDecoderUnsupportedDataFormatErr;
	if (!s->locked) { pthread_mutex_init(&s->lock, NULL); s->locked = true; }
	pthread_mutex_lock(&s->lock);
	s->session = session; s->vp9 = kind == kCMVideoCodecType_VP9;
	CFTypeRef full = CMFormatDescriptionGetExtension(f, kCMFormatDescriptionExtension_FullRangeVideo);
	s->full = full && CFGetTypeID(full) == CFBooleanGetTypeID() && CFBooleanGetValue(full);
	OSStatus r = kVTVideoDecoderNotAvailableNowErr;
	if (s->vp9 && (r = headers9(s, f))) {}             /* refused before the chip is opened; H.264's settings need the decoder to read them */
	else if (r = kVTVideoDecoderNotAvailableNowErr, (s->chip = blade_decoder_open(library())) && !*blade_decoder_error(s->chip) && !(r = headers(s, f))) r = attributes(s, (uint32_t)size.width, (uint32_t)size.height);
	SAY("start %dx%d: %d %s", size.width, size.height, (int)r, s->chip ? blade_decoder_error(s->chip) : "");
	if (r) { os_log(log_(), "not used: %{public}s (%d)", s->chip ? blade_decoder_error(s->chip) : "this format", (int)r); stop(s); }
	else os_log(log_(), "the chip decodes %{public}s %dx%d", s->vp9 ? "VP9" : "H.264", size.width, size.height);
	pthread_mutex_unlock(&s->lock);
	return r;
}

static OSStatus fill(struct state *s, const struct blade_picture *p, CVPixelBufferRef b)
{
	if (CVPixelBufferGetPlaneCount(b) != 2 || CVPixelBufferLockBaseAddress(b, 0)) return kVTVideoDecoderMalfunctionErr;
	const size_t w = CVPixelBufferGetWidth(b), h = CVPixelBufferGetHeight(b), wide = p->width < w ? p->width : w, high = p->height < h ? p->height : h;
	(void)s;
	for (size_t plane = 0; plane < 2; plane++) {
		uint8_t *to = CVPixelBufferGetBaseAddressOfPlane(b, plane);
		const uint8_t *from = plane ? p->chroma : p->luma;
		const size_t pitch = CVPixelBufferGetBytesPerRowOfPlane(b, plane), row = plane ? (wide + 1) & ~(size_t)1 : wide, rows = plane ? (high + 1) / 2 : high;
		for (size_t y = 0; y < rows && row <= pitch; y++) memcpy(to + y * pitch, from + y * p->pitch, row);
	}
	CVPixelBufferUnlockBaseAddress(b, 0);
	return noErr;
}

static OSStatus decode(Decoder d, Frame frame, CMSampleBufferRef sample, VTDecodeFrameFlags flags, VTDecodeInfoFlags *info)
{
	struct state *s = CMBaseObjectGetDerivedStorage((Object)d);
	CMBlockBufferRef data = CMSampleBufferGetDataBuffer(sample), whole = NULL;
	CMVideoFormatDescriptionRef f = CMSampleBufferGetFormatDescription(sample);
	CVPixelBufferRef out = NULL;
	struct blade_picture p;
	char *at = NULL;
	bool shown = true;
	OSStatus r = kVTVideoDecoderMalfunctionErr;

	if (info) *info = 0;
	if (!s || !s->locked) return kVTInvalidSessionErr;
	pthread_mutex_lock(&s->lock);
	if (!s->chip) { pthread_mutex_unlock(&s->lock); return kVTInvalidSessionErr; }
	if (!data) r = kVTVideoDecoderBadDataErr;
	else if (f && s->format && !CFEqual(f, s->format) && (r = headers(s, f))) {}
	else if (!CMBlockBufferIsRangeContiguous(data, 0, 0) && (r = CMBlockBufferCreateContiguous(NULL, data, NULL, NULL, 0, 0, 0, &whole))) {}
	else if (!(r = CMBlockBufferGetDataPointer(whole ? whole : data, 0, NULL, NULL, &at))) {
		const size_t size = CMBlockBufferGetDataLength(whole ? whole : data);
		if (!(s->vp9 ? blade_decoder_vp9(s->chip, (const uint8_t *)at, size, &p, &shown) : blade_decoder_picture(s->chip, (const uint8_t *)at, size, s->length_bytes, &p))) {
			os_log(log_(), "a picture failed: %{public}s", blade_decoder_error(s->chip));
			r = blade_decoder_broken(s->chip) ? kVTVideoDecoderMalfunctionErr : kVTVideoDecoderBadDataErr;
			if (r == kVTVideoDecoderMalfunctionErr) atomic_store(&broken, true);
		} else if (shown && !(flags & kVTDecodeFrame_DoNotOutputFrame) && !(r = attributes(s, p.width, p.height))) {
			CVPixelBufferPoolRef pool = VTDecoderSessionGetPixelBufferPool(s->session);
			r = pool ? CVPixelBufferPoolCreatePixelBuffer(NULL, pool, &out) : kVTAllocationFailedErr;
			if (!r) r = fill(s, &p, out);
		}
	}
	Session session = s->session;
	pthread_mutex_unlock(&s->lock);
	/* Every picture is answered once, here; the result below only says that it was taken. */
	VTDecoderSessionEmitDecodedFrame(session, frame, r, !r && !out ? kVTDecodeInfo_FrameDropped : 0, r ? NULL : out);
	if (out) CFRelease(out);
	if (whole) CFRelease(whole);
	return noErr;
}

/* A new description within a session: the same size goes on, anything else gets a new session. */
static Boolean accept(Decoder d, CMVideoFormatDescriptionRef f)
{
	struct state *s = CMBaseObjectGetDerivedStorage((Object)d);
	if (!s || !s->format || CMFormatDescriptionGetMediaSubType(f) != CMFormatDescriptionGetMediaSubType(s->format)) return false;
	const CMVideoDimensions a = CMVideoFormatDescriptionGetDimensions(f), b = CMVideoFormatDescriptionGetDimensions(s->format);
	return a.width == b.width && a.height == b.height;
}

#pragma pack(push, 4)
static const struct { uint32_t pad, version; size_t size; void *equal, *invalidate, *finalize, *describe, *get, *set, *more[2]; } base = {
	0, 1, sizeof(struct state), NULL, (void *)invalidate, (void *)finalize, (void *)describe, (void *)property, NULL, {NULL, NULL}};
static const struct { uint32_t pad, version; void *start, *decode, *supported, *set, *serial, *accept, *finish, *tile[3]; } class = {
	0, 1, (void *)start, (void *)decode, (void *)supported, NULL, NULL, (void *)accept, NULL, {NULL, NULL, NULL}};
#pragma pack(pop)
static const struct { const void *reserved, *base, *class; } table = {NULL, &base.version, &class.version};

__attribute__((visibility("default"))) OSStatus BladeVideo_CreateInstance(CMVideoCodecType kind, CFAllocatorRef a, Decoder *out)
{
	SAY("asked for a decoder of kind %08x", kind);
	if (!out || (kind != kCMVideoCodecType_H264 && kind != kCMVideoCodecType_VP9)) return kVTParameterErr;
	*out = NULL;
	const OSStatus r = CMDerivedObjectCreate(a, &table, VTVideoDecoderGetClassID(), (Object *)out);
	SAY("made: %d", (int)r);
	return r;
}

/* For the graphics driver, which macOS loads into Safari's graphics program and the shared video helper: offers the decoder in this program.
 * The rating is above Apple's own (200). */
extern OSStatus VTRegisterVideoDecoderWithInfo(CMVideoCodecType, CFDictionaryRef, void *);
__attribute__((visibility("default"))) OSStatus BladeVideo_Register(void)
{
	static atomic_bool done;
	if (atomic_exchange(&done, true)) return noErr;
	const int n = 400;
	CFNumberRef rating = CFNumberCreate(NULL, kCFNumberIntType, &n);
	const void *k[] = {CFSTR("VTRating"), CFSTR("VTIsHardwareAccelerated")}, *v[] = {rating, kCFBooleanTrue};
	CFDictionaryRef info = CFDictionaryCreate(NULL, k, v, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const OSStatus r = VTRegisterVideoDecoderWithInfo(kCMVideoCodecType_H264, info, (void *)BladeVideo_CreateInstance);
	const OSStatus r9 = getenv("BLADE_NO_VP9") ? 1 : VTRegisterVideoDecoderWithInfo(kCMVideoCodecType_VP9, info, (void *)BladeVideo_CreateInstance);
	/* Safari allows VP9 (YouTube above 1080p) on a laptop with a battery only when macOS says that the chip decodes it. macOS says so once this program has
	 * asked for its further decoders; WebKit's own function asks, and forgets an answer it got too early. Only where WebKit is loaded. */
	void (*again)(void) = r9 ? NULL : (void (*)(void))dlsym(RTLD_DEFAULT, "_ZN7WebCore30registerSupplementalVP9DecoderEv");
	if (again) again();
	SAY("VP9 in hardware, says macOS: %d", (int)VTIsHardwareDecodeSupported(kCMVideoCodecType_VP9));
	os_log(log_(), "H.264 and VP9 on the chip offered to %{public}s (%d, %d)", getprogname(), (int)r, (int)r9);
	SAY("offered: %d, VP9 %d", (int)r, (int)r9);
	CFRelease(info); CFRelease(rating);
	return r;
}

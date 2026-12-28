/*
 * The trackpad's scrolling speed. macOS 27 has the filter for it (IOHIDPointerScrollFilter) as ARM code only. Without it the fingers' raw way arrives,
 * and that is taken for lines: ten times too much, and as much for a slow finger as for a quick one; the setting does nothing.
 * This one is our own and does only the scrolling of a trackpad, with Apple's published curve code (IOHIDAcceleration, linked in, not in this
 * repository) and the curves the trackpad's driver names. The pointer's speed, mice and touch stay as they are.
 * The interface is Apple's (private.h). It runs inside WindowServer: nothing here may fail loudly.
 */
#include "private.h"
#include <atomic>
#include <cmath>
#include <new>
#include <mutex>
#include "IOHIDAcceleration.hpp"

extern "C" double IOHIDEventGetFloatValue(IOHIDEventRef, IOHIDEventField);
extern "C" uint64_t IOHIDEventGetTimeStamp(IOHIDEventRef);
extern "C" uint8_t IOHIDEventGetScrollMomentum(IOHIDEventRef);
extern "C" CFTypeRef _IOHIDEventCopyAttachment(IOHIDEventRef, CFStringRef, IOOptionBits);
extern "C" void IOHIDEventSetFloatValue(IOHIDEventRef, IOHIDEventField, double);

namespace {
#define SPEED_KEY CFSTR("HIDTrackpadScrollAcceleration")
constexpr uint32_t kScroll = 6;                         // kIOHIDEventTypeScroll; its fields X, Y, Z are 0 to 2
constexpr double kUsual = 0.3125, kLines = 0.1;          // macOS's own setting; points to lines, all that is done if there are no curves

struct Filter {
	IOHIDServiceFilterPlugInInterface *table;               // first: this is the plug-in as IOKit sees it
	std::atomic<ULONG> references;
	CFUUIDRef factory;
	std::atomic<bool> trackpad;
	std::mutex lock;                                        // for what follows
	double speed;                                           // the setting; below 0: "no acceleration", points to lines only
	CFArrayRef curves;
	double resolution, rate;
	IOHIDScrollAccelerator *axis[3];
	double last;                                            // the last factor, for hidutil
};
Filter *self(void *p) { return static_cast<Filter *>(p); }

double number(CFTypeRef v, double otherwise) {              // a 16.16 number
	double d = 0;
	return v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberDoubleType, &d) && std::isfinite(d) ? d / 65536 : otherwise;
}
void build(Filter *f) {                                     // the curve for the setting; locked
	for (auto *&a : f->axis) {
		delete a;
		a = nullptr;
		if (!f->curves || f->speed < 0) continue;
		if (auto *c = IOHIDParametricAcceleration::CreateWithParameters(f->curves, f->speed, f->resolution, f->rate)) a = new (std::nothrow) IOHIDScrollAccelerator(c, f->resolution, f->rate, 1.0);
	}
}
void take(Filter *f, CFTypeRef value) {
	const double v = number(value, NAN);
	std::lock_guard<std::mutex> hold(f->lock);
	if (std::isnan(v) || v == f->speed) return;
	f->speed = v > 3 ? 3 : v;
	build(f);
}
// Rolling on after the fingers left comes at another rate (120 a second); Apple's filter counts it as if at 60.
double rolling(IOHIDEventRef e) {
	if (!IOHIDEventGetScrollMomentum(e)) return 1;
	const CFTypeRef v = _IOHIDEventCopyAttachment(e, CFSTR("ScrollMomentumDispatchRate"), 0);
	double rate = 60;
	if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)v, kCFNumberDoubleType, &rate);
	if (v) CFRelease(v);
	return rate >= 10 && rate <= 1000 ? rate / 60 : 1;
}
void scale(Filter *f, IOHIDEventRef e, int depth) {
	if (IOHIDEventGetType(e) == kScroll) {
		const double more = rolling(e);
		for (uint32_t i = 0; i < 3; i++) {
			const IOHIDEventField field = kScroll << 16 | i;
			const double v = IOHIDEventGetFloatValue(e, field);
			if (v == 0 || !std::isfinite(v)) continue;
			double out = v * more;
			if (f->axis[i]) f->axis[i]->accelerate(&out, 1, IOHIDEventGetTimeStamp(e));
			else out *= kLines;
			out /= more;
			if (!std::isfinite(out)) out = v * kLines;
			f->last = out / v;
			IOHIDEventSetFloatValue(e, field, out);
		}
	}
	const CFArrayRef inside = depth < 4 ? IOHIDEventGetChildren(e) : nullptr;
	for (CFIndex i = 0, n = inside ? CFArrayGetCount(inside) : 0; i < n; i++) scale(f, (IOHIDEventRef)CFArrayGetValueAtIndex(inside, i), depth + 1);
}

ULONG addRef(void *p) { return ++self(p)->references; }
ULONG release(void *p) {
	Filter *const f = self(p);
	const ULONG left = --f->references;
	if (!left) {
		CFPlugInRemoveInstanceForFactory(f->factory);
		CFRelease(f->factory);
		if (f->curves) CFRelease(f->curves);
		for (auto *a : f->axis) delete a;
		delete f;
	}
	return left;
}
HRESULT query(void *p, REFIID iid, LPVOID *out) {
	const CFUUIDRef id = CFUUIDCreateFromUUIDBytes(nullptr, iid);
	const bool ours = id && (CFEqual(id, kIOHIDSimpleServiceFilterPlugInInterfaceID) || CFEqual(id, kIOHIDServiceFilterPlugInInterfaceID) || CFEqual(id, IUnknownUUID));
	if (id) CFRelease(id);
	*out = ours ? p : nullptr;
	if (ours) addRef(p);
	return ours ? S_OK : E_NOINTERFACE;
}
SInt32 match(void *p, IOHIDServiceRef service, IOOptionBits) {
	const CFTypeRef kind = IOHIDServiceCopyProperty(service, CFSTR("HIDScrollAccelerationType"));
	const bool yes = kind && CFEqual(kind, SPEED_KEY);
	if (kind) CFRelease(kind);
	self(p)->trackpad = yes;
	return yes ? 100 : 0;
}
IOHIDEventRef filter(void *p, IOHIDEventRef event) {
	Filter *const f = self(p);
	if (event && f->trackpad) {
		std::lock_guard<std::mutex> hold(f->lock);
		scale(f, event, 0);
	}
	return event;
}
void open(void *p, IOHIDServiceRef service, IOOptionBits) {
	Filter *const f = self(p);
	const CFTypeRef curves = IOHIDServiceCopyProperty(service, CFSTR("HIDScrollAccelCurves")), size = IOHIDServiceCopyProperty(service, CFSTR("HIDScrollResolution")),
		rate = IOHIDServiceCopyProperty(service, CFSTR("HIDScrollReportRate")), speed = IOHIDServiceCopyProperty(service, SPEED_KEY);
	{
		std::lock_guard<std::mutex> hold(f->lock);
		if (curves && CFGetTypeID(curves) == CFArrayGetTypeID() && !f->curves) f->curves = (CFArrayRef)CFRetain(curves);
		f->resolution = number(size, 400);
		f->rate = number(rate, FRAME_RATE);
		if (f->resolution < 1) f->resolution = 400;
		if (f->rate < 1) f->rate = FRAME_RATE;
		build(f);
	}
	take(f, speed);
	for (const CFTypeRef v : { curves, size, rate, speed }) if (v) CFRelease(v);
}
void close(void *, IOHIDServiceRef, IOOptionBits) {}
void queue(void *, dispatch_queue_t) {}
CFTypeRef copyProperty(void *p, CFStringRef key, CFTypeRef) {        // hidutil shows it: is the filter there, and what does it do?
	if (!key || !CFEqual(key, CFSTR("ServiceFilterDebug"))) return nullptr;
	Filter *const f = self(p);
	std::lock_guard<std::mutex> hold(f->lock);
	const int with = f->axis[1] != nullptr;
	const CFNumberRef n[] = { CFNumberCreate(nullptr, kCFNumberDoubleType, &f->last), CFNumberCreate(nullptr, kCFNumberDoubleType, &f->speed), CFNumberCreate(nullptr, kCFNumberIntType, &with) };
	const void *keys[] = { CFSTR("Class"), CFSTR("ScrollFactor"), CFSTR("ScrollSetting"), CFSTR("ScrollCurve") }, *values[] = { CFSTR("BladeScrollFilter"), n[0], n[1], n[2] };
	const CFDictionaryRef d = CFDictionaryCreate(nullptr, keys, values, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (const CFNumberRef x : n) if (x) CFRelease(x);
	return d;
}
void setProperty(void *p, CFStringRef key, CFTypeRef value, CFTypeRef) {
	if (key && CFEqual(key, SPEED_KEY)) take(self(p), value);
}
void setCallback(void *, IOHIDServiceEventCallback, void *, void *) {}

IOHIDServiceFilterPlugInInterface table = { nullptr, query, addRef, release, match, filter, nullptr, open, close, queue, queue, copyProperty, setProperty, nullptr, setCallback };
}

extern "C" __attribute__((visibility("default"))) void *IOHIDPointerScrollFilterFactory(CFAllocatorRef, CFUUIDRef type) {
	if (!type || !CFEqual(type, kIOHIDServiceFilterPlugInTypeID)) return nullptr;
	const CFUUIDRef factory = CFUUIDCreateFromString(nullptr, CFSTR("736169DC-A8BC-45B4-BC14-645B5526E585"));
	Filter *const f = factory ? new (std::nothrow) Filter{ &table, 1, factory, false, {}, kUsual, nullptr, 400, FRAME_RATE, {}, 1.0 } : nullptr;
	if (f) CFPlugInAddInstanceForFactory(factory);
	else if (factory) CFRelease(factory);
	return f;
}

/*
 * The trackpad's scrolling speed. macOS 27 has the filter that applies it (IOHIDPointerScrollFilter) as ARM code only, so on this laptop the setting did
 * nothing. This one is our own and does only that: scroll events of a trackpad are multiplied. The pointer's speed, mice and touch stay as they are.
 *   com.apple.trackpad.scrolling (Accessibility, Trackpad Options): 0.3125, macOS's own value: as fast as without this filter; 0.16: a fifth slower.
 * The interface is Apple's (private.h). It runs inside WindowServer: nothing here may fail loudly.
 */
#include "private.h"
#include <atomic>
#include <cmath>
#include <new>

extern "C" double IOHIDEventGetFloatValue(IOHIDEventRef, IOHIDEventField);
extern "C" void IOHIDEventSetFloatValue(IOHIDEventRef, IOHIDEventField, double);

namespace {
#define SPEED_KEY CFSTR("HIDTrackpadScrollAcceleration")
constexpr uint32_t kScroll = 6;                         // kIOHIDEventTypeScroll; its fields X, Y, Z are 0 to 2
constexpr double kUsual = 0.3125, kPerUnit = 0.2 / (kUsual - 0.16);

double factorFor(double speed) {
	if (!std::isfinite(speed) || speed < 0) return 1;       // below 0: macOS's word for "no acceleration"
	const double f = 1 + (speed - kUsual) * kPerUnit;
	return f < 0.4 ? 0.4 : f > 3 ? 3 : f;
}

struct Filter {
	IOHIDServiceFilterPlugInInterface *table;               // first: this is the plug-in as IOKit sees it
	std::atomic<ULONG> references;
	CFUUIDRef factory;
	std::atomic<bool> trackpad;
	std::atomic<double> factor;
};
Filter *self(void *p) { return static_cast<Filter *>(p); }

void take(Filter *f, CFTypeRef value) {
	double fixed = 0;
	if (value && CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)value, kCFNumberDoubleType, &fixed)) f->factor = factorFor(fixed / 65536);
}
void scale(IOHIDEventRef e, double factor, int depth) {
	if (IOHIDEventGetType(e) == kScroll) {
		for (uint32_t i = 0; i < 3; i++) {
			const IOHIDEventField field = kScroll << 16 | i;
			const double v = IOHIDEventGetFloatValue(e, field);
			if (v != 0) IOHIDEventSetFloatValue(e, field, v * factor);
		}
	}
	const CFArrayRef inside = depth < 4 ? IOHIDEventGetChildren(e) : nullptr;
	for (CFIndex i = 0, n = inside ? CFArrayGetCount(inside) : 0; i < n; i++) scale((IOHIDEventRef)CFArrayGetValueAtIndex(inside, i), factor, depth + 1);
}

ULONG addRef(void *p) { return ++self(p)->references; }
ULONG release(void *p) {
	Filter *const f = self(p);
	const ULONG left = --f->references;
	if (!left) {
		CFPlugInRemoveInstanceForFactory(f->factory);
		CFRelease(f->factory);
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
	const Filter *const f = self(p);
	const double factor = f->factor;
	if (event && f->trackpad && factor != 1) scale(event, factor, 0);
	return event;
}
void open(void *p, IOHIDServiceRef service, IOOptionBits) {
	if (const CFTypeRef v = IOHIDServiceCopyProperty(service, SPEED_KEY)) {
		take(self(p), v);
		CFRelease(v);
	}
}
void close(void *, IOHIDServiceRef, IOOptionBits) {}
void queue(void *, dispatch_queue_t) {}
CFTypeRef copyProperty(void *p, CFStringRef key, CFTypeRef) {        // hidutil shows it: is the filter there, and what does it do?
	if (!key || !CFEqual(key, CFSTR("ServiceFilterDebug"))) return nullptr;
	const Filter *const f = self(p);
	const double factor = f->trackpad ? f->factor.load() : 1;
	const CFNumberRef n = CFNumberCreate(nullptr, kCFNumberDoubleType, &factor);
	const void *keys[] = { CFSTR("Class"), CFSTR("ScrollFactor") }, *values[] = { CFSTR("BladeScrollFilter"), n };
	const CFDictionaryRef d = CFDictionaryCreate(nullptr, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (n) CFRelease(n);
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
	Filter *const f = factory ? new (std::nothrow) Filter{ &table, 1, factory, false, 1.0 } : nullptr;
	if (f) CFPlugInAddInstanceForFactory(factory);
	else if (factory) CFRelease(factory);
	return f;
}

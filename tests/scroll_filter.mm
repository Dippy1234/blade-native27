// Our scroll filter with made-up scrolling, loaded as a file the way IOKit does it. IOHIDEvent functions are macOS's own; the trackpad is a stand-in.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include "../keyboard/private.h"
extern "C" {
IOHIDEventRef IOHIDEventCreateScrollEvent(CFAllocatorRef, uint64_t, double x, double y, double z, IOOptionBits);
IOHIDEventRef IOHIDEventCreateRelativePointerEvent(CFAllocatorRef, uint64_t, double x, double y, double z, uint32_t buttons, uint32_t change, IOOptionBits);
double IOHIDEventGetFloatValue(IOHIDEventRef, IOHIDEventField);
__attribute__((visibility("default"))) CFTypeRef IOHIDServiceCopyProperty(IOHIDServiceRef s, CFStringRef key);
}
static NSDictionary *says;
CFTypeRef IOHIDServiceCopyProperty(IOHIDServiceRef, CFStringRef key) { id v = says[(__bridge NSString *)key]; return v ? CFBridgingRetain(v) : nullptr; }
static int bad;
static void need(bool ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static bool near(double a, double b) { return fabs(a - b) < 0.002; }
extern "C" void *IOHIDPointerScrollFilterFactory(CFAllocatorRef, CFUUIDRef);
int main(int, char **a) { @autoreleasepool {
	void *h = dlopen(a[1], RTLD_NOW);
	need(h && dlsym(h, "IOHIDPointerScrollFilterFactory"), "the finished file loads");
	auto **f = (IOHIDServiceFilterPlugInInterface **)IOHIDPointerScrollFilterFactory(nullptr, kIOHIDServiceFilterPlugInTypeID);
	void *full = nullptr;
	need(f && (*f)->QueryInterface(f, CFUUIDGetUUIDBytes(kIOHIDServiceFilterPlugInInterfaceID), &full) == 0 && full == f && (*f)->Release(f) == 1, "it starts and has the interface");
	need((*f)->QueryInterface(f, CFUUIDGetUUIDBytes(kIOHIDServiceFilterPlugInTypeID), &full) != 0 && !full && !IOHIDPointerScrollFilterFactory(nullptr, kIOHIDServiceFilterPlugInInterfaceID), "anything else is refused");
	const auto s = (IOHIDServiceRef)(__bridge_retained void *)[NSObject new];
	CFStringRef key = CFSTR("HIDTrackpadScrollAcceleration");
	double (^y)(double, double) = ^(double x, double v) { IOHIDEventRef e = IOHIDEventCreateScrollEvent(nullptr, 1, x, v, 0, 0), o = (*f)->filter(f, e); double r = o == e ? IOHIDEventGetFloatValue(e, 0x60001) + 1000 * IOHIDEventGetFloatValue(e, 0x60000) : NAN; CFRelease(e); return r; };
	void (^set)(id) = ^(id v) { (*f)->setPropertyForClient(f, key, (__bridge CFTypeRef)v, nullptr); };
	says = @{}; need((*f)->match(f, s, 0) == 0, "a mouse is left alone"); set(@10485); need(near(y(0, 10), 10), "and its scrolling too");
	says = @{ @"HIDScrollAccelerationType": @"HIDTrackpadScrollAcceleration", (__bridge NSString *)key: @20480 };
	need((*f)->match(f, s, 0) == 100, "a trackpad is taken"); (*f)->open(f, s, 0); (*f)->scheduleWithDispatchQueue(f, dispatch_get_main_queue());
	need(near(y(0, 10), 10), "macOS's own setting: as before"); set(@10485);
	need(near(y(0, 10), 8) && near(y(0, -10), -8) && near(y(0, 1), 0.8) && near(y(5, 0) / 1000, 4), "0.16: a fifth less, both ways and across");
	set(@"text"); set(nil); need(near(y(0, 10), 8), "nonsense changes nothing"); set(@-65536); need(near(y(0, 10), 10), "acceleration off: as before");
	set(@0); need(near(y(0, 10), 5.9), "the slowest"); set(@(65536 * 50)); need(near(y(0, 10), 30), "never more than three times"); set(@10485);
	IOHIDEventRef p = IOHIDEventCreateRelativePointerEvent(nullptr, 1, 10, 20, 0, 0, 0, 0), child = IOHIDEventCreateScrollEvent(nullptr, 1, 0, 10, 0, 0);
	IOHIDEventAppendEvent(p, child, 0); (*f)->filter(f, p);
	IOHIDEventRef in = (IOHIDEventRef)CFArrayGetValueAtIndex(IOHIDEventGetChildren(p), 0);
	need(near(IOHIDEventGetFloatValue(p, 17 << 16), 10) && near(IOHIDEventGetFloatValue(p, 17 << 16 | 1), 20), "the pointer moves as before"); need(near(IOHIDEventGetFloatValue(in, 0x60001), 8), "scrolling inside another event");
	need((*f)->filter(f, nullptr) == nullptr, "no event");
	NSDictionary *d = CFBridgingRelease((*f)->copyPropertyForClient(f, CFSTR("ServiceFilterDebug"), nullptr)); need(near([d[@"ScrollFactor"] doubleValue], 0.8), "it says what it does");
	(*f)->unscheduleFromDispatchQueue(f, dispatch_get_main_queue()); (*f)->close(f, s, 0); need((*f)->Release(f) == 0, "it ends");
	puts(bad ? "FAILED" : "PASSED"); return bad != 0;
} }

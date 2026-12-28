// Our scroll filter with made-up scrolling, loaded as a file the way IOKit does it. IOHIDEvent functions are macOS's own; the trackpad is a stand-in.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <initializer_list>
#include <mach/mach_time.h>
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
	mach_timebase_info_data_t tb; mach_timebase_info(&tb);
	__block uint64_t now = 1000000000000ull;
	// one stroke: 'way' of the trackpad's units (400 for an inch) in 'ms', at 100 events a second; what comes out, in points (ten for a line)
	double (^stroke)(double, double, bool) = ^(double way, double ms, bool across) {
		const int n = (int)(ms / 10); double sum = 0; now += 2000000000ull;
		for (int i = 0; i < n; i++, now += 10000000ull) {
			IOHIDEventRef e = IOHIDEventCreateScrollEvent(nullptr, now * tb.denom / tb.numer, across ? way / n : 0, across ? 0 : way / n, 0, 0);
			if ((*f)->filter(f, e) != e) sum = NAN;
			sum += 10 * IOHIDEventGetFloatValue(e, across ? 0x60000 : 0x60001); CFRelease(e);
		}
		return sum;
	};
	void (^set)(id) = ^(id v) { (*f)->setPropertyForClient(f, key, (__bridge CFTypeRef)v, nullptr); };
	NSDictionary *(^curve)(int, int, int, int, int) = ^(int at, int a, int b, int t1, int t2) { return @{ @"HIDAccelIndex": @(at), @"HIDAccelGainLinear": @(a), @"HIDAccelGainParabolic": @(b), @"HIDAccelTangentSpeedLinear": @(t1), @"HIDAccelTangentSpeedParabolicRoot": @(t2) }; };
	NSArray *curves = @[ curve(0, 65536, 0, 393216, 786432), curve(8192, 62259, 39322, 406323, 786432), curve(32768, 58982, 58982, 419430, 786432), curve(65536, 49152, 104858, 458752, 786432), curve(196608, 36045, 157286, 511181, 786432) ]; // as the trackpad's driver names them, not all
	says = @{}; need((*f)->match(f, s, 0) == 0, "a mouse is left alone"); set(@10485); need(near(stroke(100, 100, false), 1000), "and its scrolling too");
	says = @{ @"HIDScrollAccelerationType": @"HIDTrackpadScrollAcceleration", (__bridge NSString *)key: @20480 };
	need((*f)->match(f, s, 0) == 100, "a trackpad is taken"); (*f)->open(f, s, 0); need(fabs(stroke(100, 100, false) - 100) < 0.1, "without curves: points, not lines");
	says = @{ @"HIDScrollAccelerationType": @"HIDTrackpadScrollAcceleration", (__bridge NSString *)key: @20480, @"HIDScrollAccelCurves": curves, @"HIDScrollResolution": @26214400 };
	(*f)->open(f, s, 0); (*f)->scheduleWithDispatchQueue(f, dispatch_get_main_queue());
	const double usual = stroke(611, 300, false), slow = stroke(611, 1500, false), quick = stroke(611, 120, false);
	printf("     611 units, points out: in 1.5 s %.0f, in 0.3 s %.0f, in 0.12 s %.0f\n", slow, usual, quick);
	need(slow > 60 && slow < usual && usual < quick && quick < 3000, "a quick finger scrolls further, none ten times too far");
	need(fabs(stroke(-611, 300, false) + usual) < 0.5 && fabs(stroke(611, 300, true) - usual) < 0.5, "both ways and across alike");
	double prev = 0; bool rises = true;
	for (double v : { 0.0, 0.0735, 0.16, 0.2, 0.23, 0.25, 0.3125, 0.5, 1.0 }) { set(@((int)(v * 65536))); const double a = stroke(611, 1500, false), b = stroke(611, 300, false), c = stroke(611, 120, false); rises &= b > prev; prev = b; printf("     setting %.4f: %.2f %.2f %.2f of the usual\n", v, a / slow, b / usual, c / quick); }
	need(rises, "a higher setting scrolls further"); set(@20480);
	set(@"text"); set(nil); need(near(stroke(611, 300, false), usual), "nonsense changes nothing"); set(@-65536); need(fabs(stroke(100, 100, false) - 100) < 0.1, "acceleration off: points, not lines"); set(@20480);
	const uint64_t t0 = (now += 5000000000ull) * tb.denom / tb.numer;
	IOHIDEventRef p = IOHIDEventCreateRelativePointerEvent(nullptr, t0, 10, 20, 0, 0, 0, 0), child = IOHIDEventCreateScrollEvent(nullptr, t0, 0, 10, 0, 0);
	IOHIDEventAppendEvent(p, child, 0); (*f)->filter(f, p);
	IOHIDEventRef in = (IOHIDEventRef)CFArrayGetValueAtIndex(IOHIDEventGetChildren(p), 0);
	need(near(IOHIDEventGetFloatValue(p, 17 << 16), 10) && near(IOHIDEventGetFloatValue(p, 17 << 16 | 1), 20), "the pointer moves as before"); need(IOHIDEventGetFloatValue(in, 0x60001) < 5 && IOHIDEventGetFloatValue(in, 0x60001) > 0, "scrolling inside another event");
	need((*f)->filter(f, nullptr) == nullptr, "no event");
	NSDictionary *d = CFBridgingRelease((*f)->copyPropertyForClient(f, CFSTR("ServiceFilterDebug"), nullptr)); need([d[@"ScrollCurve"] intValue] == 1 && near([d[@"ScrollSetting"] doubleValue], 0.3125), "it says what it does");
	(*f)->unscheduleFromDispatchQueue(f, dispatch_get_main_queue()); (*f)->close(f, s, 0); need((*f)->Release(f) == 0, "it ends");
	puts(bad ? "FAILED" : "PASSED"); return bad != 0;
} }

// The Intel keyboard filter with made-up keys. The keyboard, the power notices and the HID system are stand-ins (defined here, so IOKit's are not used).
#import <Foundation/Foundation.h>
#include <atomic>
#include <mach/mach_time.h>
#include "../keyboard/private.h"
extern "C" void *IOHIDKeyboardFilterFactory(CFAllocatorRef, CFUUIDRef);
static std::atomic<int> led{-1}, repeats, downs, capsNotices;
static int need(bool ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); return !ok; }
extern "C" {
CFTypeRef IOHIDServiceCopyProperty(IOHIDServiceRef, CFStringRef key) {      // what the Surface Keyboard says of itself
	return CFEqual(key, CFSTR("HIDKeyboardSupportedModifiers")) ? CFBridgingRetain(@18751743) : nullptr;
}
Boolean IOHIDServiceSetProperty(IOHIDServiceRef, CFStringRef, CFTypeRef) { return true; }
CFTypeRef IOHIDServiceGetRegistryID(IOHIDServiceRef) { static int one = 1; static CFNumberRef n = CFNumberCreate(nullptr, kCFNumberIntType, &one); return n; }
Boolean IOHIDServiceConformsTo(IOHIDServiceRef, uint32_t page, uint32_t usage) { return page == 1 && usage == 6; }
IOReturn IOHIDServiceSetElementValue(IOHIDServiceRef, uint32_t page, uint32_t usage, CFIndex value) { if (page == 8 && usage == 2) led = (int)value; return 0; }
kern_return_t IOServiceOpen(io_service_t, task_port_t, uint32_t, io_connect_t *c) { *c = 0; return kIOReturnNotPermitted; }
IOReturn IOPMConnectionCreate(CFStringRef, uint32_t, void **) { return kIOReturnNotPermitted; }
}
static void got(void *, void *, void *, IOHIDEventRef e, IOOptionBits) {
	if (getenv("SHOW")) printf("       %llu ms type %u usage %lx down %ld flags %x\n", clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000 % 100000, IOHIDEventGetType(e), (long)IOHIDEventGetIntegerValue(e, 0x30001), (long)IOHIDEventGetIntegerValue(e, 0x30002), IOHIDEventGetEventFlags(e));
	if (IOHIDEventGetType(e) != 3) { capsNotices++; return; }
	if (IOHIDEventGetIntegerValue(e, 0x30001) == 0x2A && IOHIDEventGetIntegerValue(e, 0x30002)) { (IOHIDEventGetEventFlags(e) & 0x10000) ? repeats++ : downs++; }
}
// What the filter sends later by itself (a repeat, a Caps Lock that was held long enough) goes through the filter again, as IOKit does it.
static IOHIDServiceFilterPlugInInterface **filter;
static void again(void *, void *, void *, IOHIDEventRef e, IOOptionBits) {
	CFRetain(e); IOHIDEventRef o = (*filter)->filter(filter, e); if (o) got(nullptr, nullptr, nullptr, o, 0); CFRelease(e);
}
int main(void) { @autoreleasepool {
	int bad = 0; setvbuf(stdout, nullptr, _IONBF, 0);
	auto **const f = (IOHIDServiceFilterPlugInInterface **)IOHIDKeyboardFilterFactory(nullptr, kIOHIDServiceFilterPlugInTypeID);
	void *full = nullptr;
	bad += need(f && (*f)->QueryInterface(f, CFUUIDGetUUIDBytes(kIOHIDServiceFilterPlugInInterfaceID), &full) == 0 && full == f, "the filter starts and has the interface");
	bad += need(!IOHIDKeyboardFilterFactory(nullptr, kIOHIDServiceFilterPlugInInterfaceID), "another kind of plug-in is refused");
	const auto s = (IOHIDServiceRef)(__bridge_retained void *)[NSObject new];
	bad += need((*f)->match(f, s, 0) == 300, "it takes a keyboard");
	dispatch_queue_t q = dispatch_queue_create("keys", nullptr);
	dispatch_sync(q, ^{ filter = f; (*f)->setEventCallback(f, again, nullptr, nullptr); (*f)->open(f, s, 0); (*f)->scheduleWithDispatchQueue(f, q);
		(*f)->setPropertyForClient(f, CFSTR("HIDInitialKeyRepeat"), (__bridge CFTypeRef)@500000000ull, nullptr);
		(*f)->setPropertyForClient(f, CFSTR("HIDKeyRepeat"), (__bridge CFTypeRef)@83333333ull, nullptr); });
	void (^key)(uint32_t, bool) = ^(uint32_t usage, bool down) { dispatch_sync(q, ^{
		IOHIDEventRef e = IOHIDEventCreateKeyboardEvent(nullptr, mach_absolute_time(), 7, usage, down, 0), o = (*f)->filter(f, e); if (o) got(nullptr, nullptr, nullptr, o, 0); }); };
	key(0x2A, true); usleep(300000); if (getenv("SHOW")) puts("held"); bad += need(downs == 1 && repeats == 0, "delete: once at first");
	usleep(1200000); const int n = repeats; bad += need(n >= 9 && n <= 14, "delete held 1.5 s: repeats"); printf("     %d repeats\n", n);
	key(0x2A, false); usleep(400000); bad += need(repeats <= n + 1, "let go: stops");
	for (int want = 1; want >= 0; want--) {
		key(0x39, true); usleep(200000); key(0x39, false); usleep(200000);
		__block int state = -1; dispatch_sync(q, ^{ NSNumber *v = CFBridgingRelease((*f)->copyPropertyForClient(f, CFSTR("HIDCapsLockState"), nullptr)); state = v ? v.intValue : -1; });
		bad += need(state == want, want ? "caps lock: on" : "caps lock: off"); bad += need(led == want, want ? "its light is asked to go on" : "its light is asked to go off");
	}
	dispatch_sync(q, ^{ (*f)->unscheduleFromDispatchQueue(f, q); (*f)->close(f, s, 0); });
	printf("%s\n", bad ? "FAILED" : "PASSED"); return bad != 0;
} }

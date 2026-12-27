// SPDX-License-Identifier: MIT
// How long a turn of the laptop's screen takes, from the request to macOS's last word. usage: turn-time 90   (then turn it back: turn-time 0)
#import <Cocoa/Cocoa.h>
#import <IOKit/IOKitLib.h>
static double t0; static int seen;
static double ms(void) { return CACurrentMediaTime() * 1000 - t0; }
static void said(CGDirectDisplayID d, CGDisplayChangeSummaryFlags f, void *u) { printf("%6.0f ms  macOS: screen %s, %#x, %zux%zu\n", ms(), f & 1 ? "begins to change" : "changed", f, CGDisplayPixelsWide(d), CGDisplayPixelsHigh(d)); fflush(stdout); seen++; }
// pictures that reached the screen since the start, waited for the chip and copying (microseconds): the driver's own count
static int pictures(uint64_t *n) {
	io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("XnuIntelAccelerator"));
	NSData *d = nil; io_iterator_t all = 0;
	if (s) d = CFBridgingRelease(IORegistryEntryCreateCFProperty(s, CFSTR("BladePictures"), NULL, 0));
	if (!d && !IORegistryCreateIterator(kIOMainPortDefault, kIOServicePlane, kIORegistryIterateRecursively, &all))
		for (io_registry_entry_t e; !d && (e = IOIteratorNext(all)); IOObjectRelease(e)) d = CFBridgingRelease(IORegistryEntryCreateCFProperty(e, CFSTR("BladePictures"), NULL, 0));
	if (d.length < 32) return 0;
	memset(n, 0, 48); memcpy(n, d.bytes, MIN(d.length, 48)); return 1;
}
int main(int argc, const char **argv) {
	if (argc > 2 && !strcmp(argv[1], "pictures")) {
		uint64_t a[6], b[6]; if (!pictures(a)) { puts("no count in this kernel"); return 1; }
		double s = atof(argv[2]), t = CACurrentMediaTime(); usleep(s * 1e6); pictures(b); s = CACurrentMediaTime() - t;
		double n = b[0] - a[0]; printf("%.0f pictures a second reached the screen; each waited %.1f ms for the chip, %.1f ms copied; %llu never drawn, %llu drawn into while shown\n", n / s, n ? (b[1] - a[1]) / n / 1e3 : 0, n ? (b[2] - a[2]) / n / 1e3 : 0, b[4] - a[4], b[5] - a[5]); return 0;
	}
	@autoreleasepool {
		[NSApplication sharedApplication];
		io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeLight"));
		__block io_service_t panel = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("XnuAppleIntelFramebuffer"));
		CGDisplayRegisterReconfigurationCallback(said, NULL);
		__block int was = -1, wide = 0;
		[NSTimer scheduledTimerWithTimeInterval:0.005 repeats:YES block:^(NSTimer *t) {
			NSNumber *n = CFBridgingRelease(IORegistryEntryCreateCFProperty(panel, CFSTR("IOFBTransform"), NULL, 0));
			if (n.intValue != was) { was = n.intValue; printf("%6.0f ms  IOGraphics: turn is %#x\n", ms(), was); }
			int w = NSScreen.mainScreen.frame.size.width; if (w != wide) { wide = w; printf("%6.0f ms  apps see a desktop %d wide\n", ms(), w); }
			fflush(stdout); if (ms() > 6000) exit(0); }];
		t0 = CACurrentMediaTime() * 1000;
		if (argc > 1) IORegistryEntrySetCFProperty(s, CFSTR("BladeTurn"), (__bridge CFTypeRef)@(atoi(argv[1])));
		[NSApp run];
	}
}

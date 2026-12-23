// Touch Raw: a strip over the bottom of the screen that writes down what the Dock would be given for a finger there: the raw digitizer
// event and SkyLight's way from it to the desktop. Closes itself after 4 minutes. Log: build/touch-test/raw.log (places in this strip only).
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/message.h>
#include <dlfcn.h>
typedef const void *HID;
static FILE *out; static NSTextField *shown; static int taps;
static HID (*copyHID)(CGEventRef); static CATransform3D (*way)(CGEventRef); static CGPoint (*apply)(CGPoint, CATransform3D);
static long (*num)(HID, uint32_t); static double (*real)(HID, uint32_t); static CFArrayRef (*kids)(HID); static uint32_t (*kind)(HID); static id (*attr)(HID);
static void line(const char *what, HID e, CATransform3D t) {
	CGPoint p = CGPointMake(real(e, 0xb0000), real(e, 0xb0001)), q = apply(p, t);
	fprintf(out, "  %s type %ld index %ld id %ld mask 0x%lx range %ld touch %ld at %.4f,%.4f -> desktop %.1f,%.1f\n", what, num(e, 0xb0004), num(e, 0xb0005), num(e, 0xb0006),
		num(e, 0xb0007), num(e, 0xb0008), num(e, 0xb0009), p.x, p.y, q.x, q.y);
}
@interface Raw : NSApplication
@end
@implementation Raw
- (void)sendEvent:(NSEvent *)e {
	CGEventRef c = e.CGEvent; HID h = c ? copyHID(c) : NULL;
	fprintf(out, "%.3f any event: type %lu window %ld, hid %s kind %d\n", e.timestamp, (unsigned long)e.type, (long)e.windowNumber, h ? "yes" : "no", h ? (int)kind(h) : -1); fflush(out);
	if (h && kind(h) == 11) {
		CATransform3D t = way(c); CGPoint l = CGEventGetLocation(c);
		fprintf(out, "%.3f event %lu, says desktop %.1f,%.1f; way: scale %.4f,%.4f move %.1f,%.1f w %.3f\n", e.timestamp, (unsigned long)e.type, l.x, l.y, t.m11, t.m22, t.m41, t.m42, t.m44);
		line("hand ", h, t);
		for (id k in (__bridge NSArray *)kids(h)) line("child", (__bridge HID)k, t);
		id a = attr(h); SEL s = NSSelectorFromString(@"pathAttributes");
		NSArray *paths = [a respondsToSelector:s] ? ((id(*)(id, SEL))objc_msgSend)(a, s) : nil;
		fprintf(out, "  attributes %s, paths %d", a ? "yes" : "NO", paths ? (int)paths.count : -1);
		for (id x in paths) fprintf(out, " [index %ld id %ld]", (long)[[x valueForKey:@"pathIndex"] integerValue], (long)[[x valueForKey:@"touchIdentifier"] integerValue]);
		fprintf(out, "\n"); fflush(out);
	} else if (e.type == NSEventTypeLeftMouseDown || e.type == NSEventTypeLeftMouseUp) { fprintf(out, "%.3f mouse %lu\n", e.timestamp, (unsigned long)e.type); fflush(out); }
	if (e.type == NSEventTypeDirectTouch) shown.stringValue = [NSString stringWithFormat:@"Got it (%d). Tap 3 times here, then wait: this closes by itself.", ++taps];
	if (h) CFRelease(h);
	[super sendEvent:e];
}
@end
@interface Strip : NSView
@end
@implementation Strip
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (void)touchesBeganWithEvent:(NSEvent *)e {}
@end
int main(int n, char **v) { @autoreleasepool {
	dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", 1); dlopen("/System/Library/PrivateFrameworks/BackBoardServices.framework/BackBoardServices", 1);
	dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", 1);
#define GET(f, s) if (!(f = (__typeof__(f))dlsym(RTLD_DEFAULT, s))) { fprintf(stderr, "missing %s\n", s); return 1; }
	GET(copyHID, "CGEventCopyIOHIDEvent") GET(way, "SLEventGetLocalToDesktopTransform") GET(apply, "CA_CGPointApplyTransform") GET(num, "IOHIDEventGetIntegerValue")
	GET(real, "IOHIDEventGetFloatValue") GET(kids, "IOHIDEventGetChildren") GET(kind, "IOHIDEventGetType") GET(attr, "BKSHIDEventGetDigitizerAttributes")
	if (n > 2) { puts("OK"); return 0; }
	if (n < 2 || !(out = fopen(v[1], "w"))) return 1;
	NSApplication *a = [Raw sharedApplication]; a.activationPolicy = NSApplicationActivationPolicyAccessory;
	NSRect s = NSScreen.mainScreen.frame;
	NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(NSMinX(s), NSMinY(s), s.size.width, 110) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
	w.level = NSStatusWindowLevel; w.backgroundColor = NSColor.systemTealColor;
	Strip *p = [[Strip alloc] initWithFrame:w.contentView.bounds]; p.allowedTouchTypes = NSTouchTypeMaskDirect; w.contentView = p;
	shown = [NSTextField labelWithString:@"With your finger: tap here 3 times, in different places."]; shown.font = [NSFont systemFontOfSize:22]; shown.frame = NSMakeRect(40, 35, 1000, 40);
	[p addSubview:shown]; [w orderFrontRegardless];
	fprintf(out, "strip on a screen of %.0fx%.0f\n", s.size.width, s.size.height); fflush(out);
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 240 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ exit(0); });
	[a run];
} }

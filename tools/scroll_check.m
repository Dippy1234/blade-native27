// Does the scrolling speed reach the programs? A window measures the fingers' way and the scrolling it gets, stroke by stroke, at two speeds in turn.
// Only this window's own events are read; nothing is saved but the numbers. The speed of before is put back at the end.
#import <Cocoa/Cocoa.h>
#import <IOKit/hidsystem/IOHIDLib.h>
#import <IOKit/hidsystem/event_status_driver.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#define KEY CFSTR("HIDTrackpadScrollAcceleration")
enum { STROKES = 16 };
static NXEventHandle hid; static double before = 0.3125; static const double speeds[2] = { 0.3125, 0.0 };
static int stroke; static double way[2], got[2]; static int used[2];
static void put(double v) { IOHIDSetAccelerationWithKey(hid, KEY, v); }
static void finish(void) {
	put(before); double now = -1; IOHIDGetAccelerationWithKey(hid, KEY, &now);
	for (int i = 0; i < 2; i++) printf("setting %.4f: %d strokes, fingers %.0f points, scrolled %.0f, %.3f for each point\n", speeds[i], used[i], way[i], got[i], way[i] ? got[i] / way[i] : 0);
	if (way[0] && way[1] && got[0]) printf("slow against full: %.2f (the filter's own: 0.59)\n", got[1] / way[1] / (got[0] / way[0]));
	printf("put back: %.4f\n", now); fflush(stdout); exit(0);
}
@interface Pad : NSView { NSMutableDictionary *last; double w, g, m; BOOL any; } @end
@implementation Pad
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isFlipped { return YES; }
- (void)look:(NSEvent *)e { // the mean way of two fingers, in points
	NSSet<NSTouch *> *t = [e touchesMatchingPhase:NSTouchPhaseTouching inView:self]; double d = 0; int n = 0;
	NSMutableDictionary *now = [NSMutableDictionary new];
	for (NSTouch *x in t) { if (x.isResting) continue; double y = x.normalizedPosition.y * x.deviceSize.height; id k = x.identity; if (last[k]) { d += y - [last[k] doubleValue]; n++; } now[k] = @(y); }
	if (n == 2) w += fabs(d / 2);
	last = now;
}
- (void)touchesBeganWithEvent:(NSEvent *)e { [self look:e]; }
- (void)touchesMovedWithEvent:(NSEvent *)e { [self look:e]; }
- (void)touchesEndedWithEvent:(NSEvent *)e { last = nil; }
- (void)touchesCancelledWithEvent:(NSEvent *)e { last = nil; }
- (void)scrollWheel:(NSEvent *)e {
	if (e.phase == NSEventPhaseBegan) { w = g = 0; any = YES; }
	if (e.momentumPhase != NSEventPhaseNone) { m += fabs(e.scrollingDeltaY); return; }
	g += fabs(e.scrollingDeltaY);
	if (e.phase == NSEventPhaseEnded && any) {
		const int i = stroke & 1; any = NO;
		if (g > 20 && w > 10) { way[i] += w; got[i] += g; used[i]++; printf("  %d: setting %.4f fingers %.0f scrolled %.0f\n", stroke, speeds[i], w, g); fflush(stdout); stroke++; put(speeds[stroke & 1]); }
		else { printf("  too short: fingers %.0f scrolled %.0f\n", w, g); fflush(stdout); }
		self.needsDisplay = YES; if (stroke >= STROKES) finish();
	}
}
- (void)drawRect:(NSRect)r {
	[NSColor.windowBackgroundColor set]; NSRectFill(r);
	NSString *s = [NSString stringWithFormat:@"Scroll here with two fingers, up and down.\nLift your fingers after each stroke.\n\n%d of %d", stroke, STROKES];
	[s drawInRect:NSInsetRect(self.bounds, 40, 60) withAttributes:@{ NSFontAttributeName: [NSFont systemFontOfSize:26], NSForegroundColorAttributeName: NSColor.labelColor }];
}
@end
static void stop(int s) { put(before); _exit(1); }
int main(void) { @autoreleasepool {
	if (!(hid = NXOpenEventStatus()) || IOHIDGetAccelerationWithKey(hid, KEY, &before)) { puts("no access to the setting"); return 1; }
	signal(SIGTERM, stop); signal(SIGINT, stop); signal(SIGHUP, stop); printf("setting before: %.4f\n", before); fflush(stdout); put(speeds[0]);
	[NSApplication sharedApplication]; NSApp.activationPolicy = NSApplicationActivationPolicyRegular;
	NSWindow *n = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 640, 420) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
	Pad *p = [Pad new]; p.allowedTouchTypes = NSTouchTypeMaskIndirect; n.title = @"Scroll test"; n.contentView = p; n.level = NSFloatingWindowLevel; [n center]; [n makeKeyAndOrderFront:nil]; [n makeFirstResponder:p]; [NSApp activateIgnoringOtherApps:YES];
	dispatch_after(dispatch_time(0, 170 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ puts("time is up"); finish(); });
	[NSApp run];
} }

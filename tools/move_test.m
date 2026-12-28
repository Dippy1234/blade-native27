// SPDX-License-Identifier: MIT
// A window that moves in a circle on every screen in turn, 5 s each: how evenly macOS lets it move, and what WindowServer uses.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <stdio.h>
static double used(void)
{
	FILE *f = popen("ps -axo time,comm | awk '/WindowServer$/{n=split($1,t,\":\"); s=0; for(i=1;i<=n;i++) s=s*60+t[i]; print s; exit}'", "r");
	double s = 0;
	if (f) { if (fscanf(f, "%lf", &s) != 1) s = 0; pclose(f); }
	return s;
}
static NSUInteger only;
static double later;     // ms after the refresh: at 0 a move can land in the picture being made, and the next refresh then has nothing to draw
@interface Mover : NSObject { @public NSWindow *w; CADisplayLink *l; NSUInteger at; int n, late; double t0, last, worst, cpu; }
@end
@implementation Mover
- (void)next {
	if (l) { [l invalidate]; l = nil; }
	if (at >= NSScreen.screens.count || (only && at >= only)) { [NSApp terminate:nil]; return; }
	NSScreen *s = NSScreen.screens[at];
	NSRect f = s.frame;
	[w setFrameOrigin:NSMakePoint(NSMidX(f) - 350, NSMidY(f) - 250)];
	n = late = 0; t0 = last = worst = 0; cpu = used();
	l = [s displayLinkWithTarget:self selector:@selector(tick:)];
	l.preferredFrameRateRange = CAFrameRateRangeMake(s.maximumFramesPerSecond, s.maximumFramesPerSecond, s.maximumFramesPerSecond);
	[l addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}
- (void)tick:(CADisplayLink *)k {
	double now = CACurrentMediaTime();
	NSScreen *s = NSScreen.screens[at];
	if (!t0) t0 = now;
	else { double gap = now - last; if (gap > worst) worst = gap; if (gap > 1.6 / s.maximumFramesPerSecond) late++; n++; }
	last = now;
	double a = (now - t0) * 3;
	NSPoint to = NSMakePoint(NSMidX(s.frame) - 350 + 200 * cos(a), NSMidY(s.frame) - 250 + 150 * sin(a));
	if (later > 0) dispatch_after(dispatch_time(0, (int64_t)(later * NSEC_PER_MSEC)), dispatch_get_main_queue(), ^{ [self->w setFrameOrigin:to]; });
	else [w setFrameOrigin:to];
	if (now - t0 >= 5) {
		printf("screen %lu, %.0fx%.0f, up to %ld Hz: %.1f moves a second, %d late, longest wait %.0f ms, WindowServer %.0f%% of a core\n", at + 1,
		    s.frame.size.width, s.frame.size.height, (long)s.maximumFramesPerSecond, n / (now - t0), late, worst * 1e3, (used() - cpu) / (now - t0) * 100);
		fflush(stdout); at++; [self next];
	}
}
@end
int main(int argc, char **argv)
{
	only = argc > 1 ? strtoul(argv[1], NULL, 10) : 0;       // 1: only the first screen
	later = argc > 2 ? atof(argv[2]) : 0;
	@autoreleasepool {
		[NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
		Mover *m = [Mover new];
		m->w = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 700, 500) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
		m->w.title = @"Smoothness test"; m->w.backgroundColor = NSColor.systemGrayColor; [m->w orderFrontRegardless];
		dispatch_after(dispatch_time(0, NSEC_PER_SEC), dispatch_get_main_queue(), ^{ [m next]; });
		dispatch_after(dispatch_time(0, 40 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ exit(1); });
		[NSApp run];
	}
	return 0;
}

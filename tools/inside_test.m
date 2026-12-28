// SPDX-License-Identifier: MIT
// Something large that moves inside a still window, like scrolling: WindowServer has to draw every refresh, and neither this program nor
// WindowManager (an ARM program, translated) takes part. usage: inside-test SECONDS
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
int main(int argc, char **argv)
{
	const double seconds = argc > 1 ? atof(argv[1]) : 5;
	@autoreleasepool {
		[NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
		NSRect f = NSScreen.mainScreen.frame;
		NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(NSMidX(f) - 350, NSMidY(f) - 250, 700, 500) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
		w.title = @"Smoothness test, inside"; w.backgroundColor = NSColor.systemGrayColor; w.contentView.wantsLayer = YES;
		CALayer *page = [CALayer layer]; page.frame = CGRectMake(0, -500, 700, 1500);
		for (int i = 0; i < 30; i++) { CALayer *line = [CALayer layer]; line.frame = CGRectMake(20, 50 * i + 10, 660, 30); line.backgroundColor = [NSColor colorWithHue:i / 30.0 saturation:0.5 brightness:0.8 alpha:1].CGColor; [page addSublayer:line]; }
		w.contentView.layer.masksToBounds = YES; [w.contentView.layer addSublayer:page];
		CABasicAnimation *a = [CABasicAnimation animationWithKeyPath:@"position.y"];
		a.fromValue = @(250 - 400); a.toValue = @(250 + 400); a.duration = 1.5; a.autoreverses = YES; a.repeatCount = HUGE_VALF;
		a.preferredFrameRateRange = CAFrameRateRangeMake(120, 120, 120);
		[page addAnimation:a forKey:@"scroll"]; [w orderFrontRegardless];
		dispatch_after(dispatch_time(0, (int64_t)(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ exit(0); });
		[NSApp run];
	}
	return 0;
}

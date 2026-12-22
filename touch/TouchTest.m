// Touch Test: one window that writes down every event it gets, to see how far a finger on the screen comes.
// Log: ~/Library/Logs/TouchTest.log. It holds event kinds and positions inside this window only.
#import <AppKit/AppKit.h>
#import <objc/message.h>
static FILE *out;
static NSTextField *shown;
static int buttonPresses;
static void note(NSString *s) {
	fprintf(out, "%.3f %s\n", NSProcessInfo.processInfo.systemUptime, s.UTF8String);
	fflush(out);
	shown.stringValue = s;
}
@interface App : NSApplication
@end
@implementation App
- (void)sendEvent:(NSEvent *)e {
	NSEventType t = e.type;
	if (t != NSEventTypeKeyDown && t != NSEventTypeKeyUp && t != NSEventTypeFlagsChanged) {
		BOOL place = e.window != nil;
		NSPoint p = place ? e.locationInWindow : NSZeroPoint;
		NSString *d = @"";
		if (t == NSEventTypeDirectTouch || t == NSEventTypeGesture) {
			NSSet *all = [e touchesMatchingPhase:NSTouchPhaseAny inView:nil];
			for (NSTouch *x in all) d = [d stringByAppendingFormat:@" [touch kind=%ld phase=%lu]", (long)x.type, (unsigned long)x.phase];
		}
		if (t != NSEventTypeMouseMoved) note([NSString stringWithFormat:@"event type=%lu subtype=%d window=%d at %.0f,%.0f%@", (unsigned long)t,
			(t == NSEventTypeLeftMouseDown || t == NSEventTypeLeftMouseUp) ? (int)e.subtype : -1, place, p.x, p.y, d]);
	}
	[super sendEvent:e];
}
@end
@interface Pad : NSView
@end
@implementation Pad
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (void)drawRect:(NSRect)r { [NSColor.systemTealColor setFill]; NSRectFill(self.bounds); }
- (void)touchesBeganWithEvent:(NSEvent *)e { note(@"VIEW touchesBegan"); }
- (void)touchesEndedWithEvent:(NSEvent *)e { note(@"VIEW touchesEnded"); }
- (void)touchesCancelledWithEvent:(NSEvent *)e { note(@"VIEW touchesCancelled"); }
- (void)mouseDown:(NSEvent *)e { note(@"VIEW mouseDown"); }
- (void)mouseUp:(NSEvent *)e { note(@"VIEW mouseUp"); }
@end
@interface Main : NSObject <NSApplicationDelegate>
@property(strong) NSWindow *w;
@end
@implementation Main
- (void)press:(id)s { note([NSString stringWithFormat:@"BUTTON pressed %d", ++buttonPresses]); }
- (void)applicationDidFinishLaunching:(NSNotification *)n {
	self.w = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 700, 480) styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
	self.w.title = @"Touch Test";
	self.w.releasedWhenClosed = NO;
	NSView *v = self.w.contentView;
	Pad *pad = [[Pad alloc] initWithFrame:NSMakeRect(20, 180, 660, 220)];
	pad.allowedTouchTypes = NSTouchTypeMaskDirect | NSTouchTypeMaskIndirect;
	NSButton *b = [NSButton buttonWithTitle:@"Tap this button" target:self action:@selector(press:)];
	b.frame = NSMakeRect(200, 90, 300, 60);
	NSTextField *top = [NSTextField labelWithString:@"With a finger: tap the blue area 5 times, then the button 5 times."];
	top.frame = NSMakeRect(20, 425, 660, 24);
	top.font = [NSFont systemFontOfSize:17];
	shown = [NSTextField labelWithString:@"Nothing yet"];
	shown.frame = NSMakeRect(20, 30, 660, 24);
	for (NSView *x in @[ pad, b, top, shown ]) [v addSubview:x];
	[self.w center];
	[self.w makeKeyAndOrderFront:nil];
	[NSApp activateIgnoringOtherApps:YES];
	NSScreen *s = self.w.screen;
	SEL q = NSSelectorFromString(@"_isTouchScreen");
	note([NSString stringWithFormat:@"START touchscreen=%d", [s respondsToSelector:q] ? ((BOOL(*)(id, SEL))objc_msgSend)(s, q) : -1]);
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return YES; }
@end
int main(void) {
	@autoreleasepool {
		out = fopen([NSHomeDirectory() stringByAppendingPathComponent:@"Library/Logs/TouchTest.log"].UTF8String, "w");
		if (!out) return 1;
		App *a = (App *)[App sharedApplication];
		static Main *m; m = [Main new];
		a.delegate = m;
		a.activationPolicy = NSApplicationActivationPolicyRegular;
		[a run];
	}
}

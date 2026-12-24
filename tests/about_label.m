// A window like About This Mac's (the program must be called "System Information"): one text there before the driver comes, one set later.
#import <AppKit/AppKit.h>
#include "../metal/about_label.h"
static NSTextField *line(NSView *in, NSString *s) { NSTextField *t = [NSTextField labelWithString:s]; [in addSubview:t]; return t; }
int main(void) { @autoreleasepool {
	[NSApplication sharedApplication];
	void *info = dlopen("/System/Library/PrivateFrameworks/AppleSystemInfo.framework/AppleSystemInfo", RTLD_LAZY);
	NSString *model = CFBridgingRelease(((CFStringRef (*)(Boolean))dlsym(info, "ASI_CopyComputerModelName"))(false)), *none = CFBridgingRelease(((CFStringRef (*)(void))dlsym(info, "ASI_CopyFormattedSerialNumber"))());
	NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 200, 200) styleMask:0 backing:NSBackingStoreBuffered defer:YES]; w.releasedWhenClosed = NO;
	NSTextField *a = line(w.contentView, model), *b = line(w.contentView, @""), *c = line(w.contentView, @"16 GB");
	bladeAboutStart();
	[NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.3]];
	b.stringValue = none; c.stringValue = @"16 GB";
	printf("%s|%s|%s\n", a.stringValue.UTF8String, b.stringValue.UTF8String, c.stringValue.UTF8String);
} return 0; }

// "Install macOS 27": the window behind the button in the Surface's Recovery (Apple's macOS 26 Recovery on the BLADE stick).
// It runs install27.sh from the same folder on the stick: --check first (changes nothing), then, only after the owner has
// typed ERASE and pressed the button, --install ERASE. All the disk work is in the script; this only shows it.
// "Start Without USB" (only when --check found this stick's macOS 27 already on the drive): --startup, which copies the two
// start-up files onto the drive's EFI partition and erases nothing. "Use the Whole Drive" (same condition, after a yes in a
// dialog): --grow, which does that and then lets Apple's diskutil grow macOS 27's partition to the end of the drive.
#import <AppKit/AppKit.h>

@interface Installer : NSObject <NSApplicationDelegate, NSWindowDelegate, NSTextFieldDelegate>
@property(strong) NSWindow *window;
@property(strong) NSTextField *details, *status, *confirm;
@property(strong) NSButton *install, *quit, *startup, *grow;
@property(strong) NSProgressIndicator *progress;
@property(strong) NSString *script, *partial;
@property(strong) NSTask *task;
@property BOOL ready, running, finished, installed;
@property double stepBase;
@end

static NSTextField *label(NSString *text, CGFloat size, BOOL bold) {
	NSTextField *field = [NSTextField wrappingLabelWithString:text];
	field.font = bold ? [NSFont boldSystemFontOfSize:size] : [NSFont systemFontOfSize:size];
	field.selectable = NO;
	return field;
}

@implementation Installer

- (void)applicationDidFinishLaunching:(NSNotification *)note {
	NSString *folder = [[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent];
	self.script = [folder stringByAppendingPathComponent:@"install27.sh"];

	self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 640, 470)
	                                          styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
	                                            backing:NSBackingStoreBuffered defer:NO];
	self.window.title = @"Install macOS 27";
	self.window.delegate = self;
	NSView *view = self.window.contentView;

	NSTextField *title = label(@"Install macOS 27", 26, YES);
	title.frame = NSMakeRect(30, 405, 580, 36);
	NSTextField *subtitle = label(@"Blade Native 27 for the Surface Laptop Studio. macOS 27 is copied from this USB stick "
	                              @"onto the Surface's internal drive.", 13, NO);
	subtitle.frame = NSMakeRect(30, 360, 580, 40);
	self.details = label(@"Looking for the internal drive ...", 13, NO);
	self.details.frame = NSMakeRect(30, 215, 580, 140);
	NSTextField *ask = label(@"To erase the whole drive and install, type ERASE:", 13, YES);
	ask.frame = NSMakeRect(30, 180, 400, 20);
	self.confirm = [NSTextField textFieldWithString:@""];
	self.confirm.frame = NSMakeRect(430, 177, 180, 24);
	self.confirm.delegate = self;
	self.confirm.enabled = NO;
	self.progress = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(30, 130, 580, 20)];
	self.progress.indeterminate = NO;
	self.progress.minValue = 0;
	self.progress.maxValue = 100;
	self.status = label(@"", 13, NO);
	self.status.frame = NSMakeRect(30, 70, 580, 52);
	self.install = [NSButton buttonWithTitle:@"Erase and Install" target:self action:@selector(start:)];
	self.install.frame = NSMakeRect(440, 20, 170, 32);
	self.install.keyEquivalent = @"\r";
	self.install.enabled = NO;
	self.quit = [NSButton buttonWithTitle:@"Quit" target:self action:@selector(leave:)];
	self.quit.frame = NSMakeRect(350, 20, 80, 32);
	self.startup = [NSButton buttonWithTitle:@"Start Without USB" target:self action:@selector(startWithout:)];
	self.startup.frame = NSMakeRect(30, 20, 160, 32);
	self.startup.enabled = NO;
	self.grow = [NSButton buttonWithTitle:@"Use the Whole Drive" target:self action:@selector(growDrive:)];
	self.grow.frame = NSMakeRect(190, 20, 160, 32);
	self.grow.enabled = NO;
	for (NSView *v in @[ title, subtitle, self.details, ask, self.confirm, self.progress, self.status, self.install, self.quit, self.startup, self.grow ])
		[view addSubview:v];
	[self.window center];
	[self.window makeKeyAndOrderFront:nil];
	[NSApp activateIgnoringOtherApps:YES];

	if (![[NSFileManager defaultManager] isReadableFileAtPath:self.script]) {
		[self stopped:[NSString stringWithFormat:@"The installer script is missing: %@", self.script]];
		return;
	}
	[self run:@[ @"--check" ]];
}

- (void)run:(NSArray<NSString *> *)arguments {
	NSTask *task = [[NSTask alloc] init];
	task.executableURL = [NSURL fileURLWithPath:@"/bin/sh"];
	task.arguments = [@[ self.script ] arrayByAddingObjectsFromArray:arguments];
	NSPipe *pipe = [NSPipe pipe];
	task.standardOutput = pipe;
	task.standardError = pipe;
	task.standardInput = [NSFileHandle fileHandleWithNullDevice];
	self.partial = @"";
	__weak Installer *weak = self;
	pipe.fileHandleForReading.readabilityHandler = ^(NSFileHandle *handle) {
		NSData *data = handle.availableData;
		NSString *text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"";
		dispatch_async(dispatch_get_main_queue(), ^{ [weak received:text end:data.length == 0]; });
		if (data.length == 0) handle.readabilityHandler = nil;
	};
	task.terminationHandler = ^(NSTask *t) {
		dispatch_async(dispatch_get_main_queue(), ^{ [weak ended:t.terminationStatus]; });
	};
	self.task = task;
	NSError *error = nil;
	if (![task launchAndReturnError:&error]) [self stopped:error.localizedDescription];
}

- (void)received:(NSString *)text end:(BOOL)end {
	NSString *all = [self.partial stringByAppendingString:text];
	NSArray<NSString *> *lines = [all componentsSeparatedByString:@"\n"];
	self.partial = end ? @"" : lines.lastObject;
	NSUInteger count = end ? lines.count : lines.count - 1;
	for (NSUInteger i = 0; i < count; i++) [self line:lines[i]];
}

- (void)line:(NSString *)line {
	static NSMutableString *list;
	static NSString *disk, *name, *bytes;
	if (![line hasPrefix:@"@@"]) return;
	NSRange space = [line rangeOfString:@" "];
	NSString *key = space.location == NSNotFound ? line : [line substringToIndex:space.location];
	NSString *rest = space.location == NSNotFound ? @"" : [line substringFromIndex:space.location + 1];
	if ([key isEqual:@"@@DISK"]) disk = rest;
	else if ([key isEqual:@"@@INSTALLED"]) self.installed = YES;
	else if ([key isEqual:@"@@NAME"]) name = rest;
	else if ([key isEqual:@"@@BYTES"]) bytes = rest;
	else if ([key isEqual:@"@@LIST"]) {
		if (!list) list = [NSMutableString string];
		[list appendFormat:@"%@\n", rest];
	} else if ([key isEqual:@"@@READY"]) {
		self.ready = YES;
		double tb = bytes.doubleValue / 1e12;
		self.details.stringValue = [NSString stringWithFormat:
			@"Drive found: %@ (%@), %.1f TB, internal.\n\n"
			@"EVERYTHING on this drive will be erased: macOS 26, OpenCore and all your files. "
			@"This cannot be undone.\n\nAfter it finishes, the Surface starts macOS 27 from this USB stick.",
			name.length ? name : @"internal drive", disk, tb];
		self.details.toolTip = list;
		if (self.installed) {
			self.details.stringValue = [self.details.stringValue stringByAppendingString:
				@"\n\nmacOS 27 from this stick is already installed. \"Start Without USB\" lets the Surface start it without the stick "
				@"(nothing is erased). \"Use the Whole Drive\" gives macOS 27 all of the drive's free space (nothing is erased)."];
			self.startup.enabled = YES;
			self.grow.enabled = YES;
		}
		self.confirm.enabled = YES;
		[self.window makeFirstResponder:self.confirm];
	} else if ([key isEqual:@"@@STEP"]) {
		int step = rest.intValue;
		NSString *what = [rest substringFromIndex:MIN(rest.length, (NSUInteger)2)];
		self.stepBase = step == 1 ? 2 : step == 2 ? 5 : 90;
		self.progress.doubleValue = self.stepBase;
		self.status.stringValue = what;
	} else if ([key isEqual:@"@@PROGRESS"]) {
		NSArray *parts = [rest componentsSeparatedByString:@" "];
		if (parts.count == 2 && [parts[1] doubleValue] > 0)
			self.progress.doubleValue = 5 + 85 * [parts[0] doubleValue] / [parts[1] doubleValue];
	} else if ([key isEqual:@"@@DONE"]) {
		self.finished = YES;
		self.progress.doubleValue = 100;
		self.status.textColor = NSColor.systemGreenColor;
		self.status.stringValue = @"Done: macOS 27 is installed and every byte was checked. "
		                          @"Shut down now (Apple menu > Shut Down).";
	} else if ([key isEqual:@"@@STARTED"]) {
		self.finished = YES;
		self.progress.doubleValue = 100;
		self.status.textColor = NSColor.systemGreenColor;
		self.status.stringValue = @"Done: the Surface now starts macOS 27 by itself. Shut down (Apple menu > Shut Down), "
		                          @"take the USB stick out, then press the power button.";
	} else if ([key isEqual:@"@@GROWN"]) {
		NSArray *parts = [rest componentsSeparatedByString:@" "];
		self.finished = YES;
		self.progress.doubleValue = 100;
		self.status.textColor = NSColor.systemGreenColor;
		self.status.stringValue = [NSString stringWithFormat:@"Done: macOS 27 now has %.2f TB (was %.0f GB), and the Surface starts it "
			@"without the stick. Shut down, take the USB stick out, then press the power button.",
			[parts.lastObject doubleValue] / 1e12, [parts.firstObject doubleValue] / 1e9];
	} else if ([key isEqual:@"@@STOPPED"]) {
		[self stopped:rest];
	}
}

- (void)ended:(int)code {
	self.running = NO;
	self.quit.enabled = YES;
	if (code != 0 && !self.finished && self.status.textColor != NSColor.systemRedColor)
		[self stopped:[NSString stringWithFormat:@"The installer ended with code %d.", code]];
}

- (void)stopped:(NSString *)why {
	self.running = NO;
	self.install.enabled = NO;
	self.startup.enabled = NO;
	self.grow.enabled = NO;
	self.confirm.enabled = NO;
	self.quit.enabled = YES;
	self.status.textColor = NSColor.systemRedColor;
	self.status.stringValue = [@"Stopped: " stringByAppendingString:why];
}

- (void)controlTextDidChange:(NSNotification *)note {
	self.install.enabled = self.ready && !self.running && !self.finished && [self.confirm.stringValue isEqual:@"ERASE"];
}

- (void)start:(id)sender {
	if (!self.ready || self.running || ![self.confirm.stringValue isEqual:@"ERASE"]) return;
	self.running = YES;
	self.install.enabled = NO;
	self.confirm.enabled = NO;
	self.quit.enabled = NO;
	self.status.textColor = NSColor.labelColor;
	self.status.stringValue = @"Starting ...";
	[self run:@[ @"--install", @"ERASE" ]];
}

- (void)startWithout:(id)sender {
	if (!self.ready || !self.installed || self.running || self.finished) return;
	self.running = YES;
	self.install.enabled = NO;
	self.startup.enabled = NO;
	self.grow.enabled = NO;
	self.confirm.enabled = NO;
	self.quit.enabled = NO;
	self.status.textColor = NSColor.labelColor;
	self.status.stringValue = @"Starting ...";
	[self run:@[ @"--startup" ]];
}

- (void)growDrive:(id)sender {
	if (!self.ready || !self.installed || self.running || self.finished) return;
	NSAlert *alert = [[NSAlert alloc] init];
	alert.messageText = @"Give macOS 27 the whole drive?";
	alert.informativeText = @"macOS 27's part of the drive grows into the free space after it. Nothing is erased and your files "
		@"stay. The Surface's start-up files are put on the drive first, so it also starts without the USB stick.";
	[alert addButtonWithTitle:@"Use the Whole Drive"];
	[alert addButtonWithTitle:@"Cancel"];
	if ([alert runModal] != NSAlertFirstButtonReturn) return;
	self.running = YES;
	self.install.enabled = NO;
	self.startup.enabled = NO;
	self.grow.enabled = NO;
	self.confirm.enabled = NO;
	self.quit.enabled = NO;
	self.status.textColor = NSColor.labelColor;
	self.status.stringValue = @"Starting ...";
	[self run:@[ @"--grow" ]];
}

- (void)leave:(id)sender {
	if (!self.running) [NSApp terminate:nil];
}

- (BOOL)windowShouldClose:(NSWindow *)window {
	return !self.running;
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {
	return YES;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app {
	return self.running ? NSTerminateCancel : NSTerminateNow;
}
@end

int main(void) {
	@autoreleasepool {
		NSApplication *app = [NSApplication sharedApplication];
		app.activationPolicy = NSApplicationActivationPolicyRegular;
		Installer *delegate = [[Installer alloc] init];
		app.delegate = delegate;
		[app run];
	}
	return 0;
}

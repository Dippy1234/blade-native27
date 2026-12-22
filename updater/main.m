// Blade Updater: a window over updater/engine.py. The engine does the work without root. The two buttons at the bottom run
// the project's own scripts as administrator: macOS asks for the password itself, and this app never sees it.
#import <AppKit/AppKit.h>

@interface Updater : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property(strong) NSWindow *window;
@property(strong) NSTextField *versions, *status;
@property(strong) NSStackView *steps;
@property(strong) NSButton *go, *stick, *fixes;
@property(strong) NSProgressIndicator *bar;
@property(strong) NSDictionary *plan;
@property(strong) NSString *root, *python;
@property(strong) NSTask *task;
@property BOOL busy;
@end

static NSTextField *label(NSString *text, CGFloat size, NSFontWeight weight, NSColor *color) {
	NSTextField *f = [NSTextField wrappingLabelWithString:text];
	f.font = [NSFont systemFontOfSize:size weight:weight];
	f.textColor = color;
	f.selectable = NO;
	return f;
}

@implementation Updater

- (void)applicationDidFinishLaunching:(NSNotification *)note {
	NSDictionary *info = NSBundle.mainBundle.infoDictionary;
	self.root = info[@"BladeRoot"];
	self.python = info[@"BladePython"];
	NSMenu *menu = [NSMenu new], *app = [NSMenu new];
	[menu addItem:[NSMenuItem new]];
	menu.itemArray[0].submenu = app;
	[app addItemWithTitle:@"Quit Blade Updater" action:@selector(terminate:) keyEquivalent:@"q"];
	NSApp.mainMenu = menu;

	self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 600, 560)
		styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
		backing:NSBackingStoreBuffered defer:NO];
	self.window.title = @"Blade Updater";
	self.window.delegate = self;
	self.window.releasedWhenClosed = NO;
	self.versions = label(@"Looking for updates …", 13, NSFontWeightRegular, NSColor.secondaryLabelColor);
	self.steps = [NSStackView stackViewWithViews:@[]];
	self.steps.orientation = NSUserInterfaceLayoutOrientationVertical;
	self.steps.alignment = NSLayoutAttributeLeading;
	self.steps.spacing = 10;
	self.bar = [NSProgressIndicator new];
	self.bar.indeterminate = NO;
	self.bar.maxValue = 100;
	self.bar.hidden = YES;
	self.status = label(@"", 13, NSFontWeightRegular, NSColor.labelColor);
	self.go = [NSButton buttonWithTitle:@"Check Again" target:self action:@selector(next:)];
	self.go.keyEquivalent = @"\r";
	self.go.enabled = NO;
	self.stick = [NSButton buttonWithTitle:@"Save Way Back to USB …" target:self action:@selector(saveStick:)];
	self.fixes = [NSButton buttonWithTitle:@"Install Fixes for This macOS …" target:self action:@selector(installFixes:)];
	self.fixes.enabled = NO;
	NSBox *line = [NSBox new];
	line.boxType = NSBoxSeparator;
	NSStackView *buttons = [NSStackView stackViewWithViews:@[ self.stick, self.fixes ]];
	NSStackView *all = [NSStackView stackViewWithViews:@[ label(@"Blade Updater", 26, NSFontWeightBold, NSColor.labelColor), self.versions,
		self.steps, self.bar, self.status, self.go, line,
		label(@"This macOS: first save the working start-up files to the BLADE stick, then install the fixes.", 12, NSFontWeightRegular, NSColor.secondaryLabelColor), buttons ]];
	all.orientation = NSUserInterfaceLayoutOrientationVertical;
	all.alignment = NSLayoutAttributeLeading;
	all.spacing = 14;
	all.edgeInsets = NSEdgeInsetsMake(28, 30, 24, 30);
	self.window.contentView = all;
	for (NSView *v in @[ self.bar, line, self.status, self.versions, self.steps ]) {
		[v.widthAnchor constraintEqualToConstant:540].active = YES;
	}
	[self.window center];
	[self.window makeKeyAndOrderFront:nil];
	[NSApp activateIgnoringOtherApps:YES];
	[self refresh];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app { return YES; }

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app {
	if (!self.busy) return NSTerminateNow;
	if (!self.task) {
		self.status.stringValue = @"Files are being written. Please wait until this is finished.";
		return NSTerminateCancel;
	}
	[self.task terminate];
	return NSTerminateNow;
}
- (BOOL)windowShouldClose:(NSWindow *)w { [NSApp terminate:nil]; return NO; }

// Runs the engine; every line goes to `line` and the exit status to `end`, both on the main thread.
- (void)engine:(NSArray *)arguments line:(void (^)(NSString *))line end:(void (^)(int))end {
	NSTask *task = [NSTask new];
	task.executableURL = [NSURL fileURLWithPath:self.python];
	task.arguments = [@[ @"-u", [self.root stringByAppendingPathComponent:@"updater/engine.py"] ] arrayByAddingObjectsFromArray:arguments];
	NSPipe *pipe = [NSPipe pipe];
	task.standardOutput = pipe;
	task.standardError = NSFileHandle.fileHandleWithNullDevice;
	task.standardInput = NSFileHandle.fileHandleWithNullDevice;
	NSError *error = nil;
	if (![task launchAndReturnError:&error]) { end(-1); return; }
	self.task = task;
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
		NSMutableData *rest = [NSMutableData data];
		for (NSData *d; (d = pipe.fileHandleForReading.availableData).length;) {
			[rest appendData:d];
			for (NSRange r; (r = [rest rangeOfData:[NSData dataWithBytes:"\n" length:1] options:0 range:NSMakeRange(0, rest.length)]).length;) {
				NSString *s = [[NSString alloc] initWithData:[rest subdataWithRange:NSMakeRange(0, r.location)] encoding:NSUTF8StringEncoding];
				[rest replaceBytesInRange:NSMakeRange(0, r.location + 1) withBytes:NULL length:0];
				if (s) dispatch_async(dispatch_get_main_queue(), ^{ line(s); });
			}
		}
		[task waitUntilExit];
		dispatch_async(dispatch_get_main_queue(), ^{ self.task = nil; end(task.terminationStatus); });
	});
}

- (void)setWorking:(BOOL)on {
	self.busy = on;
	self.bar.hidden = !on;
	self.go.enabled = !on;
	self.stick.enabled = !on;
	self.fixes.enabled = !on && [self.plan[@"fixes"] boolValue];
}

- (void)refresh {
	[self setWorking:YES];
	self.bar.indeterminate = YES;
	[self.bar startAnimation:nil];
	__block NSDictionary *plan = nil;
	[self engine:@[ @"plan" ] line:^(NSString *s) {
		id o = [NSJSONSerialization JSONObjectWithData:[s dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
		if ([o isKindOfClass:NSDictionary.class]) plan = o;
	} end:^(int code) {
		[self.bar stopAnimation:nil];
		self.bar.indeterminate = NO;
		self.plan = plan;
		[self setWorking:NO];
		[self show];
	}];
}

- (void)show {
	for (NSView *v in self.steps.arrangedSubviews.copy) [v removeFromSuperview];
	self.go.title = @"Check Again";
	if (!self.plan) { self.versions.stringValue = @"The updater's engine did not answer."; return; }
	NSString *now = self.plan[@"running"];
	if (self.plan[@"error"]) {
		self.versions.stringValue = [NSString stringWithFormat:@"You have macOS %@. %@", now, self.plan[@"error"]];
		return;
	}
	if (![self.plan[@"update"] boolValue]) {
		self.versions.stringValue = [NSString stringWithFormat:@"macOS %@ is the newest version.", now];
		return;
	}
	self.versions.stringValue = [NSString stringWithFormat:@"You have macOS %@. macOS %@ is available.", now, self.plan[@"latest"]];
	NSString *next = nil;
	for (NSDictionary *s in self.plan[@"steps"]) {
		BOOL done = [s[@"state"] isEqual:@"done"], ready = [s[@"state"] isEqual:@"ready"];
		NSImage *image = [NSImage imageWithSystemSymbolName:done ? @"checkmark.circle.fill" : ready ? @"arrow.right.circle" : @"circle.dotted"
			accessibilityDescription:done ? @"Done" : ready ? @"Ready" : @"Waiting"];
		NSImageView *icon = [NSImageView imageViewWithImage:image ?: [NSImage new]];
		icon.contentTintColor = done ? NSColor.systemGreenColor : ready ? NSColor.controlAccentColor : NSColor.tertiaryLabelColor;
		NSStackView *text = [NSStackView stackViewWithViews:@[ label(s[@"title"], 14, NSFontWeightMedium, NSColor.labelColor),
			label(s[@"note"], 12, NSFontWeightRegular, NSColor.secondaryLabelColor) ]];
		text.orientation = NSUserInterfaceLayoutOrientationVertical;
		text.alignment = NSLayoutAttributeLeading;
		text.spacing = 1;
		[self.steps addArrangedSubview:[NSStackView stackViewWithViews:@[ icon, text ]]];
		if ([s[@"id"] isEqual:self.plan[@"next"]]) next = s[@"title"];
	}
	if (next) self.go.title = next;
}

- (void)next:(id)sender {
	NSString *step = self.plan[@"next"];
	if (![step isKindOfClass:NSString.class]) { self.status.stringValue = @""; [self refresh]; return; }
	[self setWorking:YES];
	self.bar.doubleValue = 0;
	self.status.stringValue = @"Starting …";
	__block NSString *stopped = nil;
	[self engine:@[ @"run", step ] line:^(NSString *s) {
		if ([s hasPrefix:@"@@STOPPED "]) stopped = [s substringFromIndex:10];
		if (![s hasPrefix:@"@@P "]) return;
		NSString *rest = [s substringFromIndex:4];
		NSRange space = [rest rangeOfString:@" "];
		if (space.length) {
			self.bar.doubleValue = [rest substringToIndex:space.location].doubleValue;
			self.status.stringValue = [rest substringFromIndex:NSMaxRange(space)];
		}
	} end:^(int code) {
		self.status.stringValue = code == 0 ? @"Finished." : [@"Stopped: " stringByAppendingString:stopped ?: @"the step did not finish."];
		[self refresh];
	}];
}

// One of the project's scripts as administrator, after a yes. "DONE" must be in what it says, not only a good exit status.
- (void)run:(NSString *)script title:(NSString *)title text:(NSString *)text button:(NSString *)button {
	NSAlert *ask = [NSAlert new];
	ask.messageText = title;
	ask.informativeText = text;
	[ask addButtonWithTitle:@"Cancel"];
	[ask addButtonWithTitle:button];
	if ([ask runModal] != NSAlertSecondButtonReturn) return;
	NSString *path = [self.root stringByAppendingPathComponent:script];
	[self setWorking:YES];
	self.bar.indeterminate = YES;
	[self.bar startAnimation:nil];
	self.status.stringValue = @"Writing. Do not restart or unplug anything …";
	NSTask *task = [NSTask new];
	task.executableURL = [NSURL fileURLWithPath:@"/usr/bin/osascript"];
	task.arguments = @[ @"-e", @"on run a", @"-e", @"do shell script \"/bin/bash \" & quoted form of (item 1 of a) & \" 2>&1\" with administrator privileges",
		@"-e", @"end run", path ];
	NSPipe *pipe = [NSPipe pipe];
	task.standardOutput = task.standardError = pipe;
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		NSString *said = @"";
		int code = -1;
		if ([task launchAndReturnError:nil]) {
			NSData *d = [pipe.fileHandleForReading readDataToEndOfFile];
			[task waitUntilExit];
			code = task.terminationStatus;
			said = [[[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding] stringByReplacingOccurrencesOfString:@"\r" withString:@"\n"] ?: @"";
		}
		dispatch_async(dispatch_get_main_queue(), ^{
			BOOL good = code == 0 && [said containsString:@"DONE"];
			[self.bar stopAnimation:nil];
			self.bar.indeterminate = NO;
			[self setWorking:NO];
			self.status.stringValue = good ? @"Done and checked." : @"It did not finish. Do not restart yet.";
			NSAlert *end = [NSAlert new];
			end.messageText = good ? @"Done" : @"It did not finish";
			end.informativeText = said.length > 900 ? [said substringFromIndex:said.length - 900] : said;
			[end runModal];
		});
	});
}

- (void)saveStick:(id)sender {
	[self run:@"tools/update_stick.sh" title:@"Save the way back to the BLADE USB stick?"
		text:@"The start-up files this laptop uses now are copied to the stick. The laptop's own drive is only read." button:@"Save to USB"];
}
- (void)installFixes:(id)sender {
	[self run:[NSString stringWithFormat:@"build/surface-ready-%@/install-to-efi.sh", self.plan[@"build"]] title:@"Install the new kernel on this laptop?"
		text:@"It replaces the start-up kernel on the laptop's own drive. It has not run on this laptop before. Save the way back to the USB stick, and start once from the stick, before you do this." button:@"Install"];
}
@end

int main(void) {
	@autoreleasepool {
		NSApplication *app = NSApplication.sharedApplication;
		static Updater *updater;
		updater = [Updater new];
		app.delegate = updater;
		app.activationPolicy = NSApplicationActivationPolicyRegular;
		[app run];
	}
}

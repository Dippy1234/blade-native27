// Blade Select: which applications draw with the Intel chip and which with the NVIDIA chip. Two lists; drag between them, or select several and press an arrow.
// It keeps one thing: the owner's list BladeNvidiaApps, which our Metal driver reads (metal/nvidia_choice.h; tools/nvidia_apps.sh is the same for the Terminal).
// "--picture <file.png>" draws the window into a file and ends; BLADE_LIST names another list, for trying things.
#import <Cocoa/Cocoa.h>
#import <Security/Security.h>
#include <sys/sysctl.h>

static NSString *listName(void) { return NSProcessInfo.processInfo.environment[@"BLADE_LIST"] ?: @"BladeNvidiaApps"; }
static NSArray<NSString *> *readList(void) {
	CFPreferencesSynchronize(kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	id v = CFBridgingRelease(CFPreferencesCopyValue((__bridge CFStringRef)listName(), kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
	NSMutableArray *out = [NSMutableArray array];
	if ([v isKindOfClass:NSArray.class]) for (id x in v) if ([x isKindOfClass:NSString.class] && ![out containsObject:x]) [out addObject:x];
	return out;
}
static BOOL writeList(NSArray<NSString *> *names) {
	CFPreferencesSetValue((__bridge CFStringRef)listName(), names.count ? (__bridge CFArrayRef)names : NULL, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	return CFPreferencesSynchronize(kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
}
static int number(const char *name) {
	int v = -1;
	size_t n = sizeof(v);
	return sysctlbyname(name, &v, &n, NULL, 0) ? -1 : v;
}

@interface App : NSObject
@property NSString *name;      // "Geekbench 7": the bundle's file name, which is what the driver compares
@property NSURL *url;          // nil: on the list, but not found on this Mac
@property NSImage *icon;
@property BOOL restricted;     // sandboxed: macOS may keep it from the NVIDIA chip
@end
@implementation App @end

@interface Chooser : NSObject <NSApplicationDelegate, NSTableViewDataSource, NSTableViewDelegate, NSSearchFieldDelegate, NSMenuItemValidation>
@property NSWindow *window;
@property NSTableView *intel, *nvidia;
@property NSTextField *intelCount, *nvidiaCount, *chip, *note;
@property NSView *light;
@property NSButton *toNvidia, *toIntel;
@property NSSearchField *search;
@property NSMutableDictionary<NSString *, App *> *apps;
@property NSArray<App *> *left, *right;
@property NSUndoManager *undo;
@end

@implementation Chooser
- (void)find {
	self.apps = self.apps ?: [NSMutableDictionary dictionary];
	NSFileManager *files = NSFileManager.defaultManager;
	for (NSString *folder in @[@"/Applications", [NSHomeDirectory() stringByAppendingPathComponent:@"Applications"], @"/Applications/Utilities", @"/System/Applications", @"/System/Applications/Utilities"]) {
		for (NSURL *u in [files contentsOfDirectoryAtURL:[NSURL fileURLWithPath:folder] includingPropertiesForKeys:nil options:NSDirectoryEnumerationSkipsHiddenFiles error:nil]) {
			if ([u.pathExtension isEqualToString:@"app"]) { [self know:u]; continue; }
			NSNumber *isFolder = nil;       // one folder deeper: makers' own folders
			if (![folder isEqualToString:@"/Applications"] || ![u getResourceValue:&isFolder forKey:NSURLIsDirectoryKey error:nil] || !isFolder.boolValue || [u.lastPathComponent isEqualToString:@"Utilities"]) continue;
			for (NSURL *w in [files contentsOfDirectoryAtURL:u includingPropertiesForKeys:nil options:NSDirectoryEnumerationSkipsHiddenFiles error:nil]) if ([w.pathExtension isEqualToString:@"app"]) [self know:w];
		}
	}
	for (NSString *path in [NSUserDefaults.standardUserDefaults arrayForKey:@"Elsewhere"]) if ([files fileExistsAtPath:path]) [self know:[NSURL fileURLWithPath:path]];
}
- (App *)know:(NSURL *)url {
	NSString *name = url.lastPathComponent.stringByDeletingPathExtension;
	App *a = self.apps[name];
	if (a.url) return a;
	a = [App new];
	a.name = name; a.url = url;
	a.icon = [NSWorkspace.sharedWorkspace iconForFile:url.path];
	self.apps[name] = a;
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
		SecStaticCodeRef code = NULL;
		CFDictionaryRef about = NULL;
		BOOL boxed = NO;
		if (!SecStaticCodeCreateWithPath((__bridge CFURLRef)url, kSecCSDefaultFlags, &code) && !SecCodeCopySigningInformation(code, kSecCSSigningInformation | kSecCSRequirementInformation, &about)) {
			NSDictionary *may = ((__bridge NSDictionary *)about)[(__bridge NSString *)kSecCodeInfoEntitlementsDict];
			boxed = [may isKindOfClass:NSDictionary.class] && [may[@"com.apple.security.app-sandbox"] boolValue];
		}
		if (about) CFRelease(about);
		if (code) CFRelease(code);
		if (boxed) dispatch_async(dispatch_get_main_queue(), ^{ a.restricted = YES; [self.intel setNeedsDisplay:YES]; [self redrawRow:a]; });
	});
	return a;
}
- (void)redrawRow:(App *)a {
	for (NSTableView *t in @[self.intel, self.nvidia]) {
		const NSUInteger i = [(t == self.intel ? self.left : self.right) indexOfObjectIdenticalTo:a];
		if (i != NSNotFound) [t reloadDataForRowIndexes:[NSIndexSet indexSetWithIndex:i] columnIndexes:[NSIndexSet indexSetWithIndex:0]];
	}
}
- (void)show {
	NSArray<NSString *> *list = readList();
	NSString *wanted = [self.search.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
	for (NSString *n in list) if (!self.apps[n]) { App *a = [App new]; a.name = n; a.icon = [NSImage imageNamed:NSImageNameApplicationIcon]; self.apps[n] = a; }
	NSMutableArray *l = [NSMutableArray array], *r = [NSMutableArray array];
	NSUInteger nl = 0, nr = 0;
	for (App *a in [self.apps.allValues sortedArrayUsingComparator:^(App *x, App *y) { return [x.name localizedStandardCompare:y.name]; }]) {
		const BOOL on = [list containsObject:a.name];
		if (!on && !a.url) continue;
		on ? nr++ : nl++;
		if (wanted.length && ![a.name localizedStandardContainsString:wanted]) continue;
		[on ? r : l addObject:a];
	}
	self.left = l; self.right = r;
	NSString *(^count)(NSUInteger, NSUInteger) = ^(NSUInteger shown, NSUInteger all) { return wanted.length ? [NSString stringWithFormat:@"%lu of %lu", shown, all] : [NSString stringWithFormat:@"%lu", all]; };
	self.intelCount.stringValue = count(l.count, nl);
	self.nvidiaCount.stringValue = count(r.count, nr);
	[self.intel reloadData]; [self.nvidia reloadData];
	[self buttons];
}
- (void)chipState {
	const int seen = number("debug.nvrm_isr_count");
	NSString *said = seen > 0 ? @"NVIDIA chip is running" : seen == 0 ? @"NVIDIA chip is not started: every app uses Intel" : @"No NVIDIA driver in this system: every app uses Intel";
	if (![self.chip.stringValue isEqualToString:said]) self.chip.stringValue = said;
	self.light.layer.backgroundColor = (seen > 0 ? NSColor.systemGreenColor : NSColor.systemOrangeColor).CGColor;
}
- (void)buttons {
	self.toNvidia.enabled = self.intel.selectedRowIndexes.count > 0;
	self.toIntel.enabled = self.nvidia.selectedRowIndexes.count > 0;
}
- (NSArray<NSString *> *)chosen:(NSTableView *)t { return [[(t == self.intel ? self.left : self.right) objectsAtIndexes:t.selectedRowIndexes] valueForKey:@"name"]; }
- (void)put:(NSArray<NSString *> *)names onNvidia:(BOOL)on {
	NSArray *before = readList();
	NSMutableArray *after = [before mutableCopy];
	NSMutableArray *moved = [NSMutableArray array];
	for (NSString *n in names) if ([after containsObject:n] != on) { on ? [after addObject:n] : [after removeObject:n]; [moved addObject:n]; }
	if (!moved.count) return;
	if (!writeList(after)) { self.note.stringValue = @"macOS did not save the change. Please try again."; NSBeep(); return; }
	[[self.undo prepareWithInvocationTarget:self] put:moved onNvidia:!on];
	self.undo.actionName = moved.count == 1 ? [NSString stringWithFormat:@"Move %@", moved[0]] : @"Move Apps";
	[self show];
	NSTableView *t = on ? self.nvidia : self.intel;
	NSArray<App *> *rows = on ? self.right : self.left;
	NSIndexSet *these = [rows indexesOfObjectsPassingTest:^(App *a, NSUInteger i, BOOL *stop) { return [moved containsObject:a.name]; }];
	[t selectRowIndexes:these byExtendingSelection:NO];
	if (these.count) [t scrollRowToVisible:these.firstIndex];
	NSMutableArray *open = [NSMutableArray array];
	for (NSRunningApplication *r in NSWorkspace.sharedWorkspace.runningApplications) {
		NSString *n = r.bundleURL.lastPathComponent.stringByDeletingPathExtension;
		if (n && [moved containsObject:n] && ![open containsObject:n]) [open addObject:n];
	}
	NSString *who = moved.count == 1 ? moved[0] : [NSString stringWithFormat:@"%lu apps", moved.count];
	self.note.stringValue = open.count ? [NSString stringWithFormat:@"Saved. Quit and reopen %@ to change chip.", [open componentsJoinedByString:@", "]]
		: [NSString stringWithFormat:@"Saved. %@ will use %@ when opened.", who, on ? @"NVIDIA" : @"Intel"];
	if (on && number("debug.nvrm_isr_count") <= 0) self.note.stringValue = @"Saved. The NVIDIA chip is not started, so apps stay on Intel until it is.";
}
- (void)moveToNvidia:(id)s { [self put:[self chosen:self.intel] onNvidia:YES]; }
- (void)moveToIntel:(id)s { [self put:[self chosen:self.nvidia] onNvidia:NO]; }
- (void)twice:(NSTableView *)t { if (t.clickedRow >= 0) [self put:@[(t == self.intel ? self.left : self.right)[t.clickedRow].name] onNvidia:t == self.intel]; }
- (void)undo:(id)s { [self.undo undo]; }
- (void)redo:(id)s { [self.undo redo]; }
- (void)findApps:(id)s { [self.window makeFirstResponder:self.search]; }
- (BOOL)validateMenuItem:(NSMenuItem *)m {
	if (m.action == @selector(undo:)) return self.undo.canUndo;
	if (m.action == @selector(redo:)) return self.undo.canRedo;
	if (m.action == @selector(moveToNvidia:)) return self.toNvidia.enabled;
	if (m.action == @selector(moveToIntel:)) return self.toIntel.enabled;
	return YES;
}
- (void)controlTextDidChange:(NSNotification *)n { [self show]; }

- (NSInteger)numberOfRowsInTableView:(NSTableView *)t { return (t == self.intel ? self.left : self.right).count; }
- (NSView *)tableView:(NSTableView *)t viewForTableColumn:(NSTableColumn *)c row:(NSInteger)row {
	App *a = (t == self.intel ? self.left : self.right)[row];
	NSTableCellView *v = [t makeViewWithIdentifier:@"app" owner:nil];
	if (!v) {
		v = [NSTableCellView new];
		v.identifier = @"app";
		NSImageView *i = [NSImageView new];
		NSTextField *n = [NSTextField labelWithString:@""], *more = [NSTextField labelWithString:@""];
		n.lineBreakMode = NSLineBreakByTruncatingTail;
		more.font = [NSFont systemFontOfSize:NSFont.smallSystemFontSize]; more.textColor = NSColor.secondaryLabelColor; more.identifier = @"more";
		[n setContentCompressionResistancePriority:200 forOrientation:NSLayoutConstraintOrientationHorizontal];
		for (NSView *x in @[i, n, more]) { x.translatesAutoresizingMaskIntoConstraints = NO; [v addSubview:x]; }
		v.imageView = i; v.textField = n;
		[NSLayoutConstraint activateConstraints:@[[i.leadingAnchor constraintEqualToAnchor:v.leadingAnchor constant:2], [i.centerYAnchor constraintEqualToAnchor:v.centerYAnchor], [i.widthAnchor constraintEqualToConstant:26], [i.heightAnchor constraintEqualToConstant:26],
			[n.leadingAnchor constraintEqualToAnchor:i.trailingAnchor constant:8], [n.centerYAnchor constraintEqualToAnchor:v.centerYAnchor],
			[more.leadingAnchor constraintGreaterThanOrEqualToAnchor:n.trailingAnchor constant:8], [more.trailingAnchor constraintEqualToAnchor:v.trailingAnchor constant:-4], [more.centerYAnchor constraintEqualToAnchor:v.centerYAnchor]]];
	}
	v.imageView.image = a.icon;
	v.textField.stringValue = a.name;
	NSTextField *more = nil;
	for (NSView *x in v.subviews) if ([x.identifier isEqualToString:@"more"]) more = (NSTextField *)x;
	more.stringValue = !a.url ? @"not found" : a.restricted && t == self.nvidia ? @"may stay on Intel" : @"";
	v.toolTip = !a.url ? @"This app is on the list, but it is not in the Applications folder." : a.restricted ? @"macOS restricts this app (sandbox). It may not be allowed to open the NVIDIA chip; then it uses Intel." : a.url.path;
	return v;
}
- (void)tableViewSelectionDidChange:(NSNotification *)n { [self buttons]; }
- (id<NSPasteboardWriting>)tableView:(NSTableView *)t pasteboardWriterForRow:(NSInteger)row {
	App *a = (t == self.intel ? self.left : self.right)[row];
	NSPasteboardItem *p = [NSPasteboardItem new];
	[p setString:a.name forType:@"local.blade.app-name"];
	return p;
}
- (NSArray<NSURL *> *)dropped:(id<NSDraggingInfo>)info {
	NSArray *urls = [info.draggingPasteboard readObjectsForClasses:@[NSURL.class] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
	return [urls filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^(NSURL *u, id b) { return [u.pathExtension.lowercaseString isEqualToString:@"app"]; }]];
}
- (NSDragOperation)tableView:(NSTableView *)t validateDrop:(id<NSDraggingInfo>)info proposedRow:(NSInteger)row proposedDropOperation:(NSTableViewDropOperation)op {
	if (info.draggingSource == t) return NSDragOperationNone;
	const BOOL ours = info.draggingSource == self.intel || info.draggingSource == self.nvidia;
	if (!ours && ![self dropped:info].count) return NSDragOperationNone;
	[t setDropRow:-1 dropOperation:NSTableViewDropOn];      // the whole list
	return ours ? NSDragOperationMove : NSDragOperationCopy;
}
- (BOOL)tableView:(NSTableView *)t acceptDrop:(id<NSDraggingInfo>)info row:(NSInteger)row dropOperation:(NSTableViewDropOperation)op {
	NSMutableArray *names = [NSMutableArray array];
	for (NSPasteboardItem *p in info.draggingPasteboard.pasteboardItems) { NSString *n = [p stringForType:@"local.blade.app-name"]; if (n) [names addObject:n]; }
	if (!names.count) for (NSURL *u in [self dropped:info]) {       // from the Finder, from anywhere
		NSString *n = u.lastPathComponent.stringByDeletingPathExtension;
		if (!self.apps[n].url) {
			NSArray *e = [NSUserDefaults.standardUserDefaults arrayForKey:@"Elsewhere"] ?: @[];
			[NSUserDefaults.standardUserDefaults setObject:[e arrayByAddingObject:u.path] forKey:@"Elsewhere"];
			[self know:u];
		}
		[names addObject:n];
	}
	[self show];
	[self put:names onNvidia:t == self.nvidia];
	return names.count > 0;
}

- (NSView *)side:(NSString *)title about:(NSString *)about table:(NSTableView **)table count:(NSTextField **)count {
	NSTextField *h = [NSTextField labelWithString:title], *s = [NSTextField labelWithString:about], *c = [NSTextField labelWithString:@""];
	h.font = [NSFont systemFontOfSize:17 weight:NSFontWeightSemibold];
	s.textColor = c.textColor = NSColor.secondaryLabelColor;
	s.font = [NSFont systemFontOfSize:NSFont.smallSystemFontSize];
	s.lineBreakMode = NSLineBreakByTruncatingTail;
	c.font = [NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightRegular];
	NSTableView *t = [NSTableView new];
	[t addTableColumn:[[NSTableColumn alloc] initWithIdentifier:@"app"]];
	t.headerView = nil; t.rowHeight = 34; t.style = NSTableViewStyleInset; t.allowsMultipleSelection = YES; t.usesAlternatingRowBackgroundColors = YES;
	t.dataSource = self; t.delegate = self; t.target = self; t.doubleAction = @selector(twice:);
	t.accessibilityLabel = title;
	[t registerForDraggedTypes:@[@"local.blade.app-name", NSPasteboardTypeFileURL]];
	[t setDraggingSourceOperationMask:NSDragOperationMove forLocal:YES];
	[t setDraggingSourceOperationMask:NSDragOperationNone forLocal:NO];
	NSScrollView *box = [NSScrollView new];
	box.documentView = t; box.hasVerticalScroller = YES; box.borderType = NSLineBorder;
	NSView *v = [NSView new];
	for (NSView *x in @[h, s, c, box]) { x.translatesAutoresizingMaskIntoConstraints = NO; [v addSubview:x]; }
	[NSLayoutConstraint activateConstraints:@[[h.topAnchor constraintEqualToAnchor:v.topAnchor], [h.leadingAnchor constraintEqualToAnchor:v.leadingAnchor], [c.firstBaselineAnchor constraintEqualToAnchor:h.firstBaselineAnchor], [c.trailingAnchor constraintEqualToAnchor:v.trailingAnchor],
		[s.topAnchor constraintEqualToAnchor:h.bottomAnchor constant:2], [s.leadingAnchor constraintEqualToAnchor:v.leadingAnchor], [s.trailingAnchor constraintLessThanOrEqualToAnchor:v.trailingAnchor],
		[box.topAnchor constraintEqualToAnchor:s.bottomAnchor constant:8], [box.leadingAnchor constraintEqualToAnchor:v.leadingAnchor], [box.trailingAnchor constraintEqualToAnchor:v.trailingAnchor], [box.bottomAnchor constraintEqualToAnchor:v.bottomAnchor]]];
	*table = t; *count = c;
	return v;
}
- (NSButton *)arrow:(NSString *)symbol says:(NSString *)says action:(SEL)action {
	NSButton *b = [NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:says] target:self action:action];
	b.bezelStyle = NSBezelStyleRounded; b.controlSize = NSControlSizeLarge; b.toolTip = says;
	return b;
}
- (void)menu {
	NSMenu *bar = [NSMenu new];
	NSMenu *(^add)(NSString *) = ^(NSString *title) { NSMenuItem *i = [bar addItemWithTitle:title action:nil keyEquivalent:@""]; i.submenu = [[NSMenu alloc] initWithTitle:title]; return i.submenu; };
	NSMenu *m = add(@"Blade Select");
	[m addItemWithTitle:@"About Blade Select" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
	[m addItem:NSMenuItem.separatorItem];
	[m addItemWithTitle:@"Hide Blade Select" action:@selector(hide:) keyEquivalent:@"h"];
	[m addItemWithTitle:@"Quit Blade Select" action:@selector(terminate:) keyEquivalent:@"q"];
	m = add(@"Edit");
	[m addItemWithTitle:@"Undo" action:@selector(undo:) keyEquivalent:@"z"];
	[m addItemWithTitle:@"Redo" action:@selector(redo:) keyEquivalent:@"Z"];
	[m addItem:NSMenuItem.separatorItem];
	[m addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
	[m addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
	[m addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
	[m addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
	[m addItemWithTitle:@"Find" action:@selector(findApps:) keyEquivalent:@"f"].target = self;
	m = add(@"Apps");
	NSMenuItem *i = [m addItemWithTitle:@"Move to NVIDIA" action:@selector(moveToNvidia:) keyEquivalent:[NSString stringWithFormat:@"%C", (unichar)NSRightArrowFunctionKey]]; i.target = self;
	i = [m addItemWithTitle:@"Move to Intel" action:@selector(moveToIntel:) keyEquivalent:[NSString stringWithFormat:@"%C", (unichar)NSLeftArrowFunctionKey]]; i.target = self;
	NSApp.mainMenu = bar;
}
- (void)applicationDidFinishLaunching:(NSNotification *)n {
	self.undo = [NSUndoManager new];
	[self menu];
	NSTableView *a, *b; NSTextField *ca, *cb;
	NSView *l = [self side:@"Intel" about:@"Saves battery. Every app starts here." table:&a count:&ca], *r = [self side:@"NVIDIA" about:@"For heavy apps: 3D, video, games." table:&b count:&cb];
	self.intel = a; self.nvidia = b; self.intelCount = ca; self.nvidiaCount = cb;
	self.search = [NSSearchField new]; self.search.placeholderString = @"Search apps"; self.search.delegate = self;
	self.toNvidia = [self arrow:@"arrow.right" says:@"Move the selected apps to NVIDIA" action:@selector(moveToNvidia:)];
	self.toIntel = [self arrow:@"arrow.left" says:@"Move the selected apps to Intel" action:@selector(moveToIntel:)];
	self.chip = [NSTextField labelWithString:@""];
	self.note = [NSTextField labelWithString:@"Drag apps between the lists, or select several (⌘-click) and use the arrows."];
	self.note.textColor = NSColor.secondaryLabelColor; self.note.lineBreakMode = NSLineBreakByTruncatingTail;
	[self.note setContentCompressionResistancePriority:200 forOrientation:NSLayoutConstraintOrientationHorizontal];
	self.light = [NSView new]; self.light.wantsLayer = YES; self.light.layer.cornerRadius = 4.5;
	self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 820, 600) styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
	self.window.title = @"Blade Select"; self.window.releasedWhenClosed = NO; self.window.minSize = NSMakeSize(640, 420);
	NSView *v = self.window.contentView;
	for (NSView *x in @[l, r, self.search, self.toNvidia, self.toIntel, self.chip, self.note, self.light]) { x.translatesAutoresizingMaskIntoConstraints = NO; [v addSubview:x]; }
	[NSLayoutConstraint activateConstraints:@[
		[self.light.leadingAnchor constraintEqualToAnchor:v.leadingAnchor constant:20], [self.light.centerYAnchor constraintEqualToAnchor:self.chip.centerYAnchor], [self.light.widthAnchor constraintEqualToConstant:9], [self.light.heightAnchor constraintEqualToConstant:9],
		[self.chip.leadingAnchor constraintEqualToAnchor:self.light.trailingAnchor constant:8], [self.chip.centerYAnchor constraintEqualToAnchor:self.search.centerYAnchor], [self.chip.trailingAnchor constraintLessThanOrEqualToAnchor:self.search.leadingAnchor constant:-12],
		[self.search.topAnchor constraintEqualToAnchor:v.topAnchor constant:16], [self.search.trailingAnchor constraintEqualToAnchor:v.trailingAnchor constant:-20], [self.search.widthAnchor constraintEqualToConstant:230],
		[l.topAnchor constraintEqualToAnchor:self.search.bottomAnchor constant:18], [l.leadingAnchor constraintEqualToAnchor:v.leadingAnchor constant:20], [l.bottomAnchor constraintEqualToAnchor:self.note.topAnchor constant:-12],
		[r.topAnchor constraintEqualToAnchor:l.topAnchor], [r.trailingAnchor constraintEqualToAnchor:v.trailingAnchor constant:-20], [r.bottomAnchor constraintEqualToAnchor:l.bottomAnchor], [r.widthAnchor constraintEqualToAnchor:l.widthAnchor],
		[self.toNvidia.leadingAnchor constraintEqualToAnchor:l.trailingAnchor constant:12], [self.toNvidia.trailingAnchor constraintEqualToAnchor:r.leadingAnchor constant:-12], [self.toNvidia.widthAnchor constraintEqualToConstant:44], [self.toNvidia.bottomAnchor constraintEqualToAnchor:l.centerYAnchor constant:18],
		[self.toIntel.leadingAnchor constraintEqualToAnchor:self.toNvidia.leadingAnchor], [self.toIntel.widthAnchor constraintEqualToAnchor:self.toNvidia.widthAnchor], [self.toIntel.topAnchor constraintEqualToAnchor:self.toNvidia.bottomAnchor constant:10],
		[self.note.leadingAnchor constraintEqualToAnchor:v.leadingAnchor constant:20], [self.note.trailingAnchor constraintLessThanOrEqualToAnchor:v.trailingAnchor constant:-20], [self.note.bottomAnchor constraintEqualToAnchor:v.bottomAnchor constant:-14]]];
	[self find]; [self show]; [self chipState];
	NSArray<NSString *> *words = NSProcessInfo.processInfo.arguments;
	const NSUInteger at = [words indexOfObject:@"--picture"];
	if (at != NSNotFound && at + 1 < words.count) {
		NSBox *ground = [[NSBox alloc] initWithFrame:v.bounds];       // a window draws its ground itself, a picture of its content has none
		ground.boxType = NSBoxCustom; ground.borderWidth = 0; ground.fillColor = NSColor.windowBackgroundColor;
		[v addSubview:ground positioned:NSWindowBelow relativeTo:nil];
		NSString *look = NSProcessInfo.processInfo.environment[@"BLADE_SEARCH"];
		if (look) { self.search.stringValue = look; [self show]; }
		if (NSProcessInfo.processInfo.environment[@"BLADE_MOVE"]) { [self.intel selectRowIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0, 2)] byExtendingSelection:NO]; [self moveToNvidia:nil]; }
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
			[v layoutSubtreeIfNeeded];
			NSBitmapImageRep *p = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
			[v cacheDisplayInRect:v.bounds toBitmapImageRep:p];
			[[p representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:words[at + 1] atomically:YES];
			if (NSProcessInfo.processInfo.environment[@"BLADE_MOVE"]) { printf("moved: %s\n", [readList() componentsJoinedByString:@", "].UTF8String); [self.undo undo]; printf("undone: %s\n", [readList() componentsJoinedByString:@", "].UTF8String);
				[self.undo redo]; printf("again: %s\n", [readList() componentsJoinedByString:@", "].UTF8String); [self.undo undo]; }
			exit(0);
		});
		return;
	}
	[NSTimer scheduledTimerWithTimeInterval:3 repeats:YES block:^(NSTimer *t) { if (self.window.occlusionState & NSWindowOcclusionStateVisible) [self chipState]; }];
	[self.window center]; [self.window setFrameAutosaveName:@"main"];
	[self.window makeKeyAndOrderFront:nil];
	[NSApp activateIgnoringOtherApps:YES];
}
- (void)applicationDidBecomeActive:(NSNotification *)n { if (self.intel) { [self find]; NSArray *a = [self chosen:self.intel], *b = [self chosen:self.nvidia]; [self show]; [self again:a in:self.intel]; [self again:b in:self.nvidia]; } }
- (void)again:(NSArray *)names in:(NSTableView *)t { [t selectRowIndexes:[(t == self.intel ? self.left : self.right) indexesOfObjectsPassingTest:^(App *a, NSUInteger i, BOOL *s) { return [names containsObject:a.name]; }] byExtendingSelection:NO]; }
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return YES; }
@end

static int icon(const char *folder) {
	[NSFileManager.defaultManager createDirectoryAtPath:@(folder) withIntermediateDirectories:YES attributes:nil error:nil];
	for (int size = 16; size <= 512; size *= 2) for (int twice = 1; twice <= 2; twice++) {
		const int px = size * twice;
		NSBitmapImageRep *p = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:px pixelsHigh:px bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
		[NSGraphicsContext saveGraphicsState];
		NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:p];
		const CGFloat u = px / 100.0;
		NSBezierPath *tile = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(10 * u, 10 * u, 80 * u, 80 * u) xRadius:18 * u yRadius:18 * u];
		[tile addClip];
		[[NSColor colorWithSRGBRed:0.13 green:0.47 blue:0.90 alpha:1] setFill]; NSRectFill(NSMakeRect(0, 0, 50 * u, px));
		[[NSColor colorWithSRGBRed:0.38 green:0.65 blue:0.10 alpha:1] setFill]; NSRectFill(NSMakeRect(50 * u, 0, 50 * u, px));
		[NSColor.whiteColor set];
		for (int k = 0; k < 2; k++) {
			NSBezierPath *w = [NSBezierPath bezierPath];
			const CGFloat y = k ? 38 : 62, d = k ? -1 : 1;
			w.lineWidth = 7 * u; w.lineCapStyle = NSLineCapStyleRound; w.lineJoinStyle = NSLineJoinStyleRound;
			[w moveToPoint:NSMakePoint((50 - 22 * d) * u, y * u)]; [w lineToPoint:NSMakePoint((50 + 22 * d) * u, y * u)];
			[w moveToPoint:NSMakePoint((50 + 12 * d) * u, (y + 9) * u)]; [w lineToPoint:NSMakePoint((50 + 22 * d) * u, y * u)]; [w lineToPoint:NSMakePoint((50 + 12 * d) * u, (y - 9) * u)];
			[w stroke];
		}
		[NSGraphicsContext restoreGraphicsState];
		[[p representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%s/icon_%dx%d%s.png", folder, size, size, twice == 2 ? "@2x" : ""] atomically:YES];
	}
	return 0;
}
int main(int argc, char **argv) { @autoreleasepool {
	if (argc > 2 && !strcmp(argv[1], "--icon")) return icon(argv[2]);
	NSApplication *app = NSApplication.sharedApplication;
	static Chooser *c;
	c = [Chooser new];
	app.delegate = c;
	const BOOL quiet = argc > 1 && !strcmp(argv[1], "--picture");
	app.activationPolicy = quiet ? NSApplicationActivationPolicyProhibited : NSApplicationActivationPolicyRegular;
	[app run];
	return 0;
} }

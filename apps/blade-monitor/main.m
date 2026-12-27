// SPDX-License-Identifier: MIT
// Blade Monitor: processor, memory, both graphics chips, heat and fan in the menu bar. Only reads, no sudo.
// Intel graphics: our kernel's own count (debug.blade_gpu_use, rootprobe/idle_sysctl.c). NVIDIA: only whether it is on, from its driver's
// registry entry; the chip is never asked anything, because that would wake it.
//   "Blade Monitor" --once     prints the numbers after one second;  --show   opens its menu at once
#import <Cocoa/Cocoa.h>
#import <IOKit/IOKitLib.h>
#import <ServiceManagement/ServiceManagement.h>
#include <mach/mach.h>
#include <sys/sysctl.h>

typedef struct { double cpu, each[64]; unsigned cores; double ram, ramAll, squeezed, swap; double gpu, gpuMemory; int heat, fan; NSString *nvidia; } Numbers;     // below 0: not known

static long whole(const char *name) { int v = 0; size_t n = sizeof(v); return sysctlbyname(name, &v, &n, NULL, 0) || n != sizeof(v) ? -1 : v; }

static NSString *nvidia(void) {
	io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("NVRM"));
	if (!s) return @"no driver";
	NSString *state = CFBridgingRelease(IORegistryEntryCreateCFProperty(s, CFSTR("nvrm-pm"), NULL, 0));
	IOObjectRelease(s);
	io_service_t d = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("NVRMDisplay"));
	id started = d ? CFBridgingRelease(IORegistryEntryCreateCFProperty(d, CFSTR("gpu-id"), NULL, 0)) : nil;
	if (d) IOObjectRelease(d);
	if (!started) return @"not started";
	if (![state isKindOfClass:NSString.class]) return @"unknown";
	return [state isEqual:@"running"] ? @"on" : [state isEqual:@"suspended"] ? @"off" : [state hasPrefix:@"lost"] ? @"lost, restart" : @"unknown";
}

static Numbers look(void) {
	static uint32_t before[64][CPU_STATE_MAX]; static BOOL again;
	static uint64_t busyBefore, timeBefore;
	Numbers n = { .cpu = -1, .gpu = -1, .gpuMemory = -1 };
	natural_t cores = 0; processor_info_array_t info = NULL; mach_msg_type_number_t count = 0;
	host_t host = mach_host_self();
	if (host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &cores, &info, &count) == KERN_SUCCESS) {
		double all = 0, used = 0;
		n.cores = MIN(cores, 64);
		for (unsigned c = 0; c < n.cores; c++) {
			uint32_t t[CPU_STATE_MAX]; double sum = 0;
			for (int i = 0; i < CPU_STATE_MAX; i++) { uint32_t v = (uint32_t)info[c * CPU_STATE_MAX + i]; t[i] = v - before[c][i]; before[c][i] = v; sum += t[i]; }
			n.each[c] = sum ? 100 * (sum - t[CPU_STATE_IDLE]) / sum : 0;
			all += sum; used += sum - t[CPU_STATE_IDLE];
		}
		vm_deallocate(mach_task_self(), (vm_address_t)info, count * sizeof(integer_t));
		if (again && all) n.cpu = 100 * used / all;
		again = YES;
	}
	vm_statistics64_data_t v; mach_msg_type_number_t words = HOST_VM_INFO64_COUNT;
	uint64_t memory = 0; size_t size = sizeof(memory);
	sysctlbyname("hw.memsize", &memory, &size, NULL, 0);
	n.ramAll = memory / 1073741824.0;
	if (host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&v, &words) == KERN_SUCCESS) {      // as Activity Monitor: apps, wired, compressed
		double page = vm_kernel_page_size / 1073741824.0;
		n.squeezed = v.compressor_page_count * page;
		n.ram = ((double)v.internal_page_count - v.purgeable_count + v.wire_count + v.compressor_page_count) * page;
	}
	mach_port_deallocate(mach_task_self(), host);
	struct xsw_usage swap; size = sizeof(swap);
	n.swap = sysctlbyname("vm.swapusage", &swap, &size, NULL, 0) ? 0 : swap.xsu_used / 1073741824.0;
	uint64_t g[4] = {0}; size = sizeof(g);                  // ns with work, ns now, bytes held, 0
	if (!sysctlbyname("debug.blade_gpu_use", g, &size, NULL, 0) && size == sizeof(g)) {
		if (timeBefore && g[1] > timeBefore) n.gpu = MIN(100, 100.0 * (g[0] - busyBefore) / (g[1] - timeBefore));
		busyBefore = g[0]; timeBefore = g[1];
		n.gpuMemory = g[2] / 1073741824.0;
	}
	n.heat = (int)whole("debug.blade_fan_heat"); n.fan = (int)whole("debug.blade_fan_rpm");
	n.nvidia = nvidia();
	return n;
}

static NSString *bar(double part) {
	int full = (int)lround(MAX(0, MIN(100, part)) / 10);
	return [[@"" stringByPaddingToLength:full withString:@"▮" startingAtIndex:0] stringByPaddingToLength:10 withString:@"▯" startingAtIndex:0];
}

static NSArray<NSString *> *lines(Numbers n) {
	NSString *(^row)(NSString *, NSString *, NSString *) = ^(NSString *name, NSString *b, NSString *rest) {
		return [NSString stringWithFormat:@"%@ %@  %@", [name stringByPaddingToLength:7 withString:@" " startingAtIndex:0], b, rest]; };
	NSMutableString *each = [NSMutableString string];
	for (unsigned c = 0; c < n.cores; c++) [each appendFormat:@"%3.0f ", n.each[c]];
	return @[
		n.cpu < 0 ? row(@"CPU", bar(0), @"…") : row(@"CPU", bar(n.cpu), [NSString stringWithFormat:@"%.0f %%", n.cpu]),
		[NSString stringWithFormat:@"        each: %@", each],
		row(@"RAM", bar(100 * n.ram / n.ramAll), [NSString stringWithFormat:@"%.1f of %.0f GB", n.ram, n.ramAll]),
		[NSString stringWithFormat:@"        compressed %.1f GB, swap %.1f GB", n.squeezed, n.swap],
		n.gpu >= 0 ? row(@"Intel", bar(n.gpu), [NSString stringWithFormat:@"%.0f %%, %.1f GB", n.gpu, n.gpuMemory]) : row(@"Intel", bar(0), n.gpuMemory < 0 ? @"needs the next kernel" : @"…"),
		row(@"NVIDIA", @"", n.nvidia),
		[NSString stringWithFormat:@"Heat    %@, fan %@", n.heat < 0 ? @"?" : [NSString stringWithFormat:@"%d °C", n.heat], n.fan < 0 ? @"?" : [NSString stringWithFormat:@"%d rpm", n.fan]],
	];
}

// The laptop's picture turns by itself when the screen lies on the keyboard (light/kext/motion.inc). 1 on, 0 off, -1: this kernel cannot.
static int turning(int set) {
	io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeLight"));
	if (!s) return -1;
	NSString *state = CFBridgingRelease(IORegistryEntryCreateCFProperty(s, CFSTR("BladeMotionState"), NULL, 0));
	int is = !state || [state hasPrefix:@"no "] || [state hasPrefix:@"switched"] ? -1 : 1;
	if (is >= 0 && set >= 0) IORegistryEntrySetCFProperty(s, CFSTR("BladeTurnAuto"), set ? kCFBooleanTrue : kCFBooleanFalse);
	if (is >= 0) { NSNumber *on = CFBridgingRelease(IORegistryEntryCreateCFProperty(s, CFSTR("BladeTurnAuto"), NULL, 0)); is = !on || on.boolValue; }
	IOObjectRelease(s);
	return is;
}

// The laptop's screen on its edge: macOS begins with 1600 x 2400 small dots; the same picture twice as sharp (800 x 1200) is one of its sizes.
// Chosen once for each direction, then macOS remembers what the owner chose.
static void sharp(void) {
	CGDirectDisplayID d[8]; uint32_t n = 0;
	if (CGGetActiveDisplayList(8, d, &n)) return;
	for (uint32_t i = 0; i < n; i++) {
		int turned = (int)CGDisplayRotation(d[i]);
		if (!CGDisplayIsBuiltin(d[i]) || (turned != 90 && turned != 270)) continue;
		NSString *done = [NSString stringWithFormat:@"Sharp%d", turned];
		CGDisplayModeRef now = CGDisplayCopyDisplayMode(d[i]);
		BOOL small = now && CGDisplayModeGetWidth(now) == CGDisplayModeGetPixelWidth(now);
		size_t dots = now ? CGDisplayModeGetPixelWidth(now) : 0;
		if (now) CGDisplayModeRelease(now);
		if (!small || [NSUserDefaults.standardUserDefaults boolForKey:done]) continue;
		NSArray *all = CFBridgingRelease(CGDisplayCopyAllDisplayModes(d[i], (__bridge CFDictionaryRef)@{ (id)kCGDisplayShowDuplicateLowResolutionModes: @YES }));
		for (id one in all) {
			CGDisplayModeRef m = (__bridge CGDisplayModeRef)one; CGDisplayConfigRef c;
			if (CGDisplayModeGetPixelWidth(m) != dots || CGDisplayModeGetWidth(m) * 2 != dots || CGBeginDisplayConfiguration(&c)) continue;
			CGConfigureDisplayWithDisplayMode(c, d[i], m, NULL);
			if (!CGCompleteDisplayConfiguration(c, kCGConfigurePermanently)) [NSUserDefaults.standardUserDefaults setBool:YES forKey:done];
			break;
		}
	}
}

@interface Monitor : NSObject <NSApplicationDelegate, NSMenuDelegate>
@end
@implementation Monitor { NSStatusItem *item; NSMenu *menu; NSArray<NSMenuItem *> *rows, *apps; NSMenuItem *login, *turn; NSTimer *timer; BOOL open, asking; NSString *shown; NSDictionary *mono; }

- (void)applicationDidFinishLaunching:(NSNotification *)note {
	mono = @{ NSFontAttributeName: [NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightRegular], NSForegroundColorAttributeName: NSColor.labelColor };
	item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
	item.autosaveName = @"BladeMonitor";
	item.button.font = [NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightRegular];
	item.button.title = @"CPU …";
	menu = [NSMenu new]; menu.delegate = self; menu.autoenablesItems = NO;
	NSMutableArray *a = [NSMutableArray array], *b = [NSMutableArray array];
	for (NSUInteger i = 0; i < lines(look()).count; i++) [a addObject:[menu addItemWithTitle:@"" action:@selector(nothing:) keyEquivalent:@""]];
	[menu addItem:NSMenuItem.separatorItem];
	NSMenuItem *head = [menu addItemWithTitle:@"Busiest (100 % is one core)" action:nil keyEquivalent:@""]; head.enabled = NO;
	for (int i = 0; i < 5; i++) [b addObject:[menu addItemWithTitle:@"" action:@selector(nothing:) keyEquivalent:@""]];
	[menu addItem:NSMenuItem.separatorItem];
	[menu addItemWithTitle:@"Open Activity Monitor" action:@selector(activity:) keyEquivalent:@""];
	turn = [menu addItemWithTitle:@"Turn the screen automatically" action:@selector(turn:) keyEquivalent:@""];
	if ([NSUserDefaults.standardUserDefaults boolForKey:@"TurnOff"]) turning(0);       // the kernel begins with it on
	login = [menu addItemWithTitle:@"Open at login" action:@selector(login:) keyEquivalent:@""];
	[menu addItemWithTitle:@"Quit Blade Monitor" action:@selector(terminate:) keyEquivalent:@"q"].target = NSApp;
	for (NSMenuItem *m in menu.itemArray) if (m.action && !m.target) m.target = self;
	rows = a; apps = b; item.menu = menu;
	timer = [NSTimer timerWithTimeInterval:2 target:self selector:@selector(tick) userInfo:nil repeats:YES];
	timer.tolerance = 0.3;
	[NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];       // also while the menu is open
	if ([NSProcessInfo.processInfo.arguments containsObject:@"--show"]) [item.button performSelector:@selector(performClick:) withObject:nil afterDelay:1];
}
- (void)nothing:(id)sender {}
- (void)tick {
	Numbers n = look();
	NSString *t = [NSString stringWithFormat:@"CPU %.0f%%  RAM %.0f%%", MAX(0, n.cpu), 100 * n.ram / n.ramAll];
	if (n.gpu >= 0) t = [t stringByAppendingFormat:@"  GPU %.0f%%", n.gpu];
	if ([n.nvidia isEqual:@"on"]) t = [t stringByAppendingString:@"  NV"];
	if (![t isEqual:shown]) item.button.title = shown = t;      // a new title costs a picture
	if (!open) return;
	NSArray *l = lines(n);
	for (NSUInteger i = 0; i < rows.count; i++) [self put:l[i] in:rows[i]];
	[self ask];
}
- (void)put:(NSString *)s in:(NSMenuItem *)m { m.attributedTitle = [[NSAttributedString alloc] initWithString:s attributes:mono]; }
- (void)ask {
	if (asking) return;
	asking = YES;
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
		NSTask *ps = [NSTask new]; NSPipe *out = [NSPipe pipe];
		ps.executableURL = [NSURL fileURLWithPath:@"/bin/ps"]; ps.arguments = @[@"-Aceo", @"pcpu=,comm=", @"-r"];
		ps.standardOutput = out; ps.standardError = NSFileHandle.fileHandleWithNullDevice;
		NSData *d = [ps launchAndReturnError:nil] ? [out.fileHandleForReading readDataToEndOfFile] : nil;
		NSArray *all = [[[NSString alloc] initWithData:d ?: NSData.data encoding:NSUTF8StringEncoding] ?: @"" componentsSeparatedByString:@"\n"];
		dispatch_async(dispatch_get_main_queue(), ^{
			self->asking = NO;
			for (NSUInteger i = 0, k = 0; i < self->apps.count; k++) {
				NSString *l = k < all.count ? all[k] : @"";
				if ([l hasSuffix:@" ps"]) continue;
				NSScanner *s = [NSScanner scannerWithString:l]; double use = 0; [s scanDouble:&use];
				NSString *name = [[l substringFromIndex:s.scanLocation] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
				[self put:name.length ? [NSString stringWithFormat:@"%5.0f %%  %@", use, name] : @"" in:self->apps[i++]];
			}
		});
	});
}
- (void)menuWillOpen:(NSMenu *)m { open = YES; int t = turning(-1); turn.hidden = t < 0; turn.state = t > 0; login.state = SMAppService.mainAppService.status == SMAppServiceStatusEnabled; [self tick]; }
- (void)menuDidClose:(NSMenu *)m { open = NO; }
- (void)activity:(id)sender { [NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:@"/System/Applications/Utilities/Activity Monitor.app"]]; }
- (void)applicationDidChangeScreenParameters:(NSNotification *)note { sharp(); }
- (void)turn:(id)sender { int t = turning(turn.state ? 0 : 1); [NSUserDefaults.standardUserDefaults setBool:t == 0 forKey:@"TurnOff"]; }
- (void)login:(id)sender {
	NSError *e = nil; SMAppService *s = SMAppService.mainAppService;
	BOOL good = s.status == SMAppServiceStatusEnabled ? [s unregisterAndReturnError:&e] : [s registerAndReturnError:&e];
	if (good) return;
	NSAlert *a = [NSAlert new]; a.messageText = @"macOS did not accept this."; a.informativeText = e.localizedDescription ?: @""; [NSApp activateIgnoringOtherApps:YES]; [a runModal];
}
@end

static int icon(NSString *folder) {
	[NSFileManager.defaultManager createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
	for (int s = 16; s <= 512; s *= 2) for (int x = 1; x <= 2; x++) {
		CGFloat p = s * x;
		NSBitmapImageRep *r = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:p pixelsHigh:p bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
		NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:r];
		[[NSColor colorWithRed:.10 green:.12 blue:.16 alpha:1] set];
		[[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(p * .08, p * .08, p * .84, p * .84) xRadius:p * .19 yRadius:p * .19] fill];
		CGFloat h[] = {.28, .48, .36, .56}; NSArray *c = @[NSColor.systemGreenColor, NSColor.systemBlueColor, NSColor.systemTealColor, NSColor.systemOrangeColor];
		for (int i = 0; i < 4; i++) { [(NSColor *)c[i] set]; [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(p * (.21 + .155 * i), p * .22, p * .11, p * h[i]) xRadius:p * .03 yRadius:p * .03] fill]; }
		NSString *f = [NSString stringWithFormat:@"%@/icon_%dx%d%@.png", folder, s, s, x == 2 ? @"@2x" : @""];
		if (![[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:f atomically:YES]) return 1;
	}
	return 0;
}

int main(int argc, const char **argv) {
	@autoreleasepool {
		if (argc > 2 && !strcmp(argv[1], "--icon")) return icon(@(argv[2]));
		if (argc > 1 && !strcmp(argv[1], "--once")) { look(); sleep(1); for (NSString *l in lines(look())) puts(l.UTF8String); return 0; }
		NSApplication *app = NSApplication.sharedApplication; Monitor *m = [Monitor new];
		app.activationPolicy = NSApplicationActivationPolicyAccessory; app.delegate = m; [app run];
	}
	return 0;
}

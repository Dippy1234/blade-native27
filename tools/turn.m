// SPDX-License-Identifier: GPL-2.0-only
// Gives BladeLight one property (tools/turn.sh):  blade-turn BladeTurnAuto true | blade-turn BladeTurn 90
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
int main(int argc, const char **argv) {
	@autoreleasepool {
		if (argc != 3) return 2;
		io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeLight"));
		if (!s) { puts("The sensor's driver is not running."); return 1; }
		id value = !strcmp(argv[2], "true") ? @YES : !strcmp(argv[2], "false") ? @NO : @(atoi(argv[2]));
		kern_return_t r = IORegistryEntrySetCFProperty(s, (__bridge CFStringRef)@(argv[1]), (__bridge CFTypeRef)value);
		if (r) printf("Not taken (%#x). This needs the kernel with the turning part.\n", r);
		return r != 0;
	}
}

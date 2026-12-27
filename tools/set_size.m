// SPDX-License-Identifier: MIT
// The size of the laptop's own screen, until the next login. No sudo.
//   set-size now              its width
//   set-size WIDTH PIXELS     e.g. 1600 3200: 1600 wide, drawn with 3200 dots
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
int main(int argc, char **argv) {
	CGDirectDisplayID all[8], d = 0; uint32_t n = 0;
	if (CGGetActiveDisplayList(8, all, &n)) return 1;
	for (uint32_t i = 0; i < n; i++) if (CGDisplayIsBuiltin(all[i])) d = all[i];
	if (!d) { puts("the laptop's screen is off"); return 1; }
	if (argc == 2 && !strcmp(argv[1], "now")) { printf("%zu\n", CGDisplayPixelsWide(d)); return 0; }
	if (argc != 3) return 1;
	NSArray *modes = CFBridgingRelease(CGDisplayCopyAllDisplayModes(d, (__bridge CFDictionaryRef)@{ (id)kCGDisplayShowDuplicateLowResolutionModes: @YES }));
	for (id one in modes) {
		CGDisplayModeRef m = (__bridge CGDisplayModeRef)one; CGDisplayConfigRef c;
		if (CGDisplayModeGetWidth(m) != (size_t)atoi(argv[1]) || CGDisplayModeGetPixelWidth(m) != (size_t)atoi(argv[2])) continue;
		if (CGBeginDisplayConfiguration(&c)) return 1;
		CGConfigureDisplayWithDisplayMode(c, d, m, NULL);
		return CGCompleteDisplayConfiguration(c, kCGConfigureForSession) ? 1 : 0;
	}
	puts("not offered"); return 1;
}

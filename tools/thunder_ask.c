// Asks BladeThunder (thunder/kext) to look at the Thunderbolt chip or to start Apple's driver: thunder_ask look|monitors|start|plan|light|screen|dark|direct|copy. Needs root.
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <string.h>

int
main(int argc, char **argv)
{
	static const char *const known[] = {"look", "monitors", "start", "plan", "light", "screen", "dark", "direct", "copy"};
	int right = 0;
	for (unsigned i = 0; argc == 2 && i < sizeof(known) / sizeof(known[0]); i++) {
		right |= !strcmp(argv[1], known[i]);
	}
	if (!right) {
		return 2;
	}
	io_service_t hand = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeThunder"));
	if (!hand) {
		puts("STOPPED: this kernel has no Thunderbolt switch");
		return 1;
	}
	CFStringRef what = CFStringCreateWithCString(NULL, argv[1], kCFStringEncodingUTF8);
	const kern_return_t answer = IORegistryEntrySetCFProperty(hand, what, kCFBooleanTrue);
	printf("%s: %s (%#x)\n", argv[1], answer ? "did not work" : "done", answer);
	return answer != 0;
}

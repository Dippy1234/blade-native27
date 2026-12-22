/* Shows which media keys (HID page 12 only: volume, play, brightness) the Surface keyboard sends. Ordinary typing is neither asked for nor shown.
 * media-keys [seconds]     media-keys access: only asks whether macOS lets this terminal listen */
#include <IOKit/hid/IOHIDLib.h>
extern uint32_t IOHIDCheckAccess(uint32_t);               /* from IOHIDLib.h of newer SDKs; 1 = listen */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *name(uint32_t u) { switch (u) { case 0xcd: return "play/pause"; case 0xb0: return "play"; case 0xb1: return "pause"; case 0xe9: return "volume up"; case 0xea: return "volume down"; case 0xe2: return "mute";
	case 0xb5: return "next"; case 0xb6: return "previous"; case 0x6f: return "brighter"; case 0x70: return "darker"; } return "another media key"; }
static void got(void *c, IOReturn r, void *s, IOHIDValueRef v)
{
	IOHIDElementRef e = IOHIDValueGetElement(v); const uint32_t page = IOHIDElementGetUsagePage(e), u = IOHIDElementGetUsage(e); const long n = IOHIDValueGetIntegerValue(v);
	if (page != 12) return;
	if (n && u != 0xffffffff && u) { printf("  %s (code %#x, value %ld)\n", name(u == 1 ? (uint32_t)n : u), u, n); fflush(stdout); }
}
int main(int c, char **v)
{
	const int a = (int)IOHIDCheckAccess(1);
	printf("listening allowed: %s\n", a == 0 ? "yes" : a == 1 ? "no" : "not decided yet");
	if (c > 1 && !strcmp(v[1], "access")) return a;
	IOHIDManagerRef m = IOHIDManagerCreate(NULL, 0);
	const void *k = CFSTR(kIOHIDProductKey), *p = CFSTR("Surface Keyboard");
	CFDictionaryRef d = CFDictionaryCreate(NULL, &k, &p, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const int page = 12; CFNumberRef pn = CFNumberCreate(NULL, kCFNumberIntType, &page); const void *ek = CFSTR(kIOHIDElementUsagePageKey), *ev = pn;
	IOHIDManagerSetDeviceMatching(m, d); IOHIDManagerSetInputValueMatching(m, CFDictionaryCreate(NULL, &ek, &ev, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
	IOHIDManagerRegisterInputValueCallback(m, got, NULL); IOHIDManagerScheduleWithRunLoop(m, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
	const IOReturn r = IOHIDManagerOpen(m, 0);
	if (r) { printf("STOPPED: macOS does not let this terminal listen (%#x)\n", r); return 1; }
	const int s = c > 1 ? atoi(v[1]) : 20;
	printf("Press VOLUME UP once, then PLAY/PAUSE three times. %d seconds.\n", s); fflush(stdout);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, s, false); puts("DONE"); return 0;
}

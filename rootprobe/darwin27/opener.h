// LaunchServices opens apps. On an Intel processor it refuses every ARM-only app before the kernel is asked. It has two small functions
// for that, right after each other: "is this process translated" and "is a translator there". Found by their code, in any macOS version,
// and only in the memory copy of the page: both now say yes. LaunchServices then takes ARM apps and Intel apps, as on an Apple silicon Mac
// with Rosetta. Nothing else in macOS uses these two functions. No kernel calls here: tests/opener.c runs this on a real library cache.
#ifndef BLADE_OPENER_H
#define BLADE_OPENER_H
#include <stdint.h>
#include <string.h>
// cmpq $0, X(%rip); je; push; mov; call X; pop; jmp; xor; movzbl; ret. 0xaa: any byte (none of the fixed ones is 0xaa)
static const uint8_t blade_opener_was[28] = {0x48, 0x83, 0x3d, 0xaa, 0xaa, 0xaa, 0xaa, 0x00, 0x74, 0x0c, 0x55, 0x48, 0x89, 0xe5, 0xe8, 0xaa, 0xaa, 0xaa, 0xaa,
	0x5d, 0xeb, 0x02, 0x31, 0xc0, 0x0f, 0xb6, 0xc0, 0xc3};
static const uint8_t blade_opener_now[6] = {0xb8, 1, 0, 0, 0, 0xc3};            // mov $1, %eax; ret
// Changes the page if the two are on it. Where they were found, or -1.
static inline int blade_opener_page(uint8_t *p, uint32_t size)
{
	for (uint32_t i = 0; i + 56 <= size; i++) {
		if (p[i] != 0x48 || p[i + 1] != 0x83 || p[i + 2] != 0x3d) continue;
		uint32_t k = 0;
		while (k < 56 && (blade_opener_was[k % 28] == 0xaa || p[i + k] == blade_opener_was[k % 28])) k++;
		if (k < 56) continue;
		memcpy(p + i, blade_opener_now, 6); memcpy(p + i + 28, blade_opener_now, 6);
		return (int)i;
	}
	return -1;
}
// The search for an app (for a link, a file, an extension) has a check of its own: is this ARM kind among those the processor runs, by dyld's
// list, which on Intel has no ARM kind. A "no" also keeps an app's links and file types out of the app list when it is made. Now: yes for
// every ARM kind; the Intel half of the function stays. The code from "ARM?" on to its return, 80 bytes.
static const uint8_t blade_search_was[80] = {0x48, 0x83, 0x3d, 0xaa, 0xaa, 0xaa, 0xaa, 0xff, 0x75, 0x62, 0xbf, 0x0c, 0x00, 0x00, 0x01, 0x89, 0xde, 0xe8, 0xaa, 0xaa, 0xaa, 0xaa,
	0x48, 0x85, 0xc0, 0x74, 0x2c, 0x48, 0x8b, 0x0d, 0xaa, 0xaa, 0xaa, 0xaa, 0x48, 0x8b, 0x11, 0x48, 0x8b, 0x49, 0x08, 0x48, 0x39, 0xca, 0x74, 0x11, 0x48, 0x39, 0x02,
	0x74, 0x0c, 0x48, 0x83, 0xc2, 0x08, 0x48, 0x39, 0xca, 0x75, 0xf2, 0x48, 0x89, 0xca, 0x48, 0x39, 0xca, 0x0f, 0x95, 0xc0, 0xeb, 0x02, 0x31, 0xc0, 0x48, 0x83, 0xc4, 0x08,
	0x5b, 0x5d, 0xc3};
static const uint8_t blade_search_now[4] = {0xb0, 1, 0xeb, 0x45};               // mov $1, %al; jmp to the return
static inline int blade_search_page(uint8_t *p, uint32_t size)
{
	for (uint32_t i = 0; i + 80 <= size; i++) {
		if (p[i] != 0x48 || p[i + 1] != 0x83 || p[i + 2] != 0x3d || p[i + 7] != 0xff) continue;
		uint32_t k = 0;
		while (k < 80 && (blade_search_was[k] == 0xaa || p[i + k] == blade_search_was[k])) k++;
		if (k < 80) continue;
		memcpy(p + i, blade_search_now, 4);
		return (int)i;
	}
	return -1;
}
// The two helpers of configd that exist for Apple's chips only (see blade_absent in bluetooth.inc), found by name, so that an update keeps this:
// a question to them waits for ever, and airportd asks the first before every join. The changed names have no owner: the answer is "not there" at once.
static const struct { const char *was, *now; } blade_absent_names[2] = {
	{"com.apple.network.EAPOLController", "com.apple.network.EAPOLContabsent"},
	{"com.apple.networking.captivenetworksupport", "com.apple.networking.captivenetworksabsent"},
};
static inline int blade_absent_page(uint8_t *p, uint32_t size, int which)
{
	const char *was = blade_absent_names[which].was;
	const uint32_t n = (uint32_t)strlen(was) + 1;           // with the 0 at the end; and one before it: the whole text, not a part
	for (uint32_t i = 1; i + n <= size; i++) {
		if (p[i] != 'c' || p[i + 10] != 'n' || p[i - 1] != 0 || memcmp(p + i, was, n) != 0) continue;
		memcpy(p + i, blade_absent_names[which].now, n);
		return (int)i;
	}
	return -1;
}
#endif

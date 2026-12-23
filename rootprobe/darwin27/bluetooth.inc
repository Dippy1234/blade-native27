/*
 * macOS 27's bluetoothd (26B131 and 26C91, Intel) uses a USB Bluetooth chip only from a few makers and looks for Apple's own chip on
 * PCIe. The Blade's is Intel's 8087:0036 on USB, the Surface's 8087:0029. A few places in its code are changed in memory, each after the page passed
 * its signature check; the file stays as it is. Known by the hash of its signature, so no other build or program is
 * touched. blade-bt=0 leaves bluetoothd alone.
 */
#include "darwin27/say.h"
#include "darwin27/opener.h"
struct blade_bt_change { uint32_t at; uint8_t size; uint8_t was[8], now[8]; const char *what; };

static const uint8_t blade_bt_cdhash[CS_CDHASH_LEN] = {
	0x50, 0x31, 0x9e, 0x6d, 0x64, 0xc3, 0x72, 0x40, 0xf4, 0xe3, 0xe6, 0x8b, 0xaf, 0x24, 0x81, 0x41, 0x21, 0x68, 0x53, 0x70
};

static const struct blade_bt_change blade_bt_changes[] = {
	/* cmpl $0xa12 (CSR), %edx: the maker taken as an ordinary USB dongle, now Intel */
	{0x1029c6, 6, {0x81, 0xfa, 0x12, 0x0a, 0x00, 0x00}, {0x81, 0xfa, 0x87, 0x80, 0x00, 0x00}, "maker"},
	/* xorl %r14d, %r14d: no Apple chip on record meant no dongle either; now movb $1, %r14b */
	{0x1f86a6, 3, {0x45, 0x31, 0xf6}, {0x41, 0xb6, 0x01}, "no Apple chip needed"},
	/* movl $7, %ebx: the connection when the Mac model says nothing, PCIe; now 0, USB */
	{0x16cea6, 5, {0xbb, 0x07, 0x00, 0x00, 0x00}, {0xbb, 0x00, 0x00, 0x00, 0x00}, "USB"},
	/* call: BlueTool's "boot" script, the firmware of Apple's chips. It fails here after 9 s, and bluetoothd then never looks
	 * for a dongle. IntelBluetoothFirmware has loaded this chip's. Now xorl %eax, %eax (done well) and a nop. */
	{0x3a567f, 5, {0xe8, 0xec, 0xf2, 0xff, 0xff}, {0x31, 0xc0, 0x0f, 0x1f, 0x00}, "no Apple firmware"},
};

/*
 * 27.3.1 (26C91). The first four are the ones above. The others are what Intel's chips need for Bluetooth LE, found with the patterns
 * of github.com/Ersiter/Eric-BlueToolFixup 38c9029 (GPL-2.0), each present exactly once; build/bluetooth-sites-26C91.txt has the list.
 * Left out: its changes for the resolving list (they need its USB event filter) and for spatial audio.
 * bluetooth/kext/BladeBluetooth.cpp sends the random addresses that these changes expect.
 */
static const uint8_t blade_bt_cdhash_26c91[CS_CDHASH_LEN] = {
	0x77, 0xad, 0xff, 0xdf, 0xf1, 0xe7, 0xcf, 0x59, 0x52, 0x36, 0x00, 0x57, 0x62, 0xe4, 0x18, 0x43, 0x39, 0xe6, 0x07, 0x26
};
static const struct blade_bt_change blade_bt_changes_26c91[] = {
	{0x102c36, 6, {0x81, 0xfa, 0x12, 0x0a, 0x00, 0x00}, {0x81, 0xfa, 0x87, 0x80, 0x00, 0x00}, "maker"},
	{0x1f8bf6, 3, {0x45, 0x31, 0xf6}, {0x41, 0xb6, 0x01}, "no Apple chip needed"},
	{0x16d382, 5, {0xbb, 0x07, 0x00, 0x00, 0x00}, {0xbb, 0x00, 0x00, 0x00, 0x00}, "USB"},
	{0x3a5ca5, 5, {0xe8, 0xec, 0xf2, 0xff, 0xff}, {0x31, 0xc0, 0x0f, 0x1f, 0x00}, "no Apple firmware"},
	/* the chip's type is 0, "unknown"; the checks for Apple's types 1 to 1999 and 1 to 6000 let it pass */
	{0x20b173, 8, {0x81, 0xf9, 0x6f, 0x17, 0x00, 0x00, 0x77, 0x30}, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, "type may be 0"},
	{0x37b1a3, 7, {0x81, 0xf9, 0xcf, 0x07, 0x00, 0x00, 0x72}, {0x81, 0xf9, 0xcf, 0x07, 0x00, 0x00, 0xeb}, "type check 1"},
	{0x3c1009, 7, {0x81, 0xf9, 0xcf, 0x07, 0x00, 0x00, 0x72}, {0x81, 0xf9, 0xcf, 0x07, 0x00, 0x00, 0xeb}, "type check 2"},
	{0x3c1225, 7, {0x81, 0xf9, 0xcf, 0x07, 0x00, 0x00, 0x72}, {0x81, 0xf9, 0xcf, 0x07, 0x00, 0x00, 0xeb}, "type check 3"},
	/* extended advertising and scans: the chip has them */
	{0x472531, 6, {0x0f, 0x84, 0x5c, 0x01, 0x00, 0x00}, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, "advertising sets"},
	{0x472542, 6, {0xff, 0x91, 0x30, 0x0a, 0x00, 0x00}, {0xb8, 0x01, 0x00, 0x00, 0x00, 0x90}, "advertising sets, answer"},
	{0x472287, 6, {0x0f, 0x84, 0x5f, 0x01, 0x00, 0x00}, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, "extended scans"},
	{0x472298, 6, {0xff, 0x91, 0xc0, 0x0a, 0x00, 0x00}, {0xb8, 0x01, 0x00, 0x00, 0x00, 0x90}, "extended scans, answer"},
	{0x577c3e, 7, {0x31, 0xff, 0xe8, 0xb2, 0x89, 0xca, 0xff}, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, "advertising address"},
	{0x2228e3, 6, {0x0f, 0x84, 0x80, 0x00, 0x00, 0x00}, {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00}, "advertising address again"},
	{0x577808, 4, {0x41, 0x0f, 0xb6, 0xfd}, {0x6a, 0x01, 0x5f, 0x90}, "extended connect"},
	{0x191ed3, 4, {0x48, 0x0f, 0x44, 0xd0}, {0x0f, 0x1f, 0x40, 0x00}, "LE events"},
	/* keys stay on this Mac: asking for the ones shared through iCloud fails here */
	{0x3743a3, 4, {0x0f, 0xb6, 0x4d, 0x9c}, {0x31, 0xc9, 0x90, 0x90}, "local keys, write"},
	{0x3747ce, 4, {0x0f, 0xb6, 0x4d, 0xc4}, {0x31, 0xc9, 0x90, 0x90}, "local keys, read"},
	/* AirPods: no sound without the chip's clock, which Intel's does not give in Apple's way */
	{0x4bc870, 4, {0x45, 0x85, 0xf6, 0x74}, {0x45, 0x31, 0xf6, 0xeb}, "headphones"},
};
static const struct { const uint8_t *cdhash; const struct blade_bt_change *changes; uint32_t count; } blade_bt_builds[] = {
	{blade_bt_cdhash, blade_bt_changes, sizeof(blade_bt_changes) / sizeof(blade_bt_changes[0])},
	{blade_bt_cdhash_26c91, blade_bt_changes_26c91, sizeof(blade_bt_changes_26c91) / sizeof(blade_bt_changes_26c91[0])},
};

/*
 * bluetoothd is compressed on the disk in blocks of 64 KiB. When APFS reads a block again while a changed page of it is still in memory,
 * the program gets SIGBUS (found by IntelBTUnified, solved this way in Eric-BlueToolFixup). So changed pages of a block that is about to be
 * read are thrown out first; they come back from the disk, are checked and changed again. bsd/vm/vnode_pager.c asks here.
 */
static vnode_t blade_bt_vnode;
static uint32_t blade_bt_vid;
static memory_object_offset_t blade_bt_pages[32];
static uint32_t blade_bt_page_count;

static void
blade_bt_remember(vnode_t vp, memory_object_offset_t page)
{
	if (blade_bt_vnode != vp || blade_bt_vid != vnode_vid(vp)) {
		os_atomic_store(&blade_bt_page_count, 0, release);
		blade_bt_vid = vnode_vid(vp);
		blade_bt_vnode = vp;
	}
	const uint32_t n = blade_bt_page_count;
	for (uint32_t i = 0; i < n; i++) {
		if (blade_bt_pages[i] == page) {
			return;
		}
	}
	if (n < sizeof(blade_bt_pages) / sizeof(blade_bt_pages[0])) {
		blade_bt_pages[n] = page;
		os_atomic_store(&blade_bt_page_count, n + 1, release);
	}
}

void blade_bt_pagein(vnode_t vp, memory_object_offset_t start, memory_object_offset_t size);
void
blade_bt_pagein(vnode_t vp, memory_object_offset_t start, memory_object_offset_t size)
{
	const uint32_t n = os_atomic_load(&blade_bt_page_count, acquire);
	const memory_object_offset_t block = ~(memory_object_offset_t)0xffff, end = start + size;

	if (__probable(n == 0 || vp != blade_bt_vnode) || size == 0 || blade_bt_vid != vnode_vid(vp)) {
		return;
	}
	for (uint32_t i = 0; i < n; i++) {
		const memory_object_offset_t page = blade_bt_pages[i];
		if ((page & block) >= (start & block) && (page & block) <= ((end - 1) & block) && (page < start || page >= end)) {
			(void)ubc_msync(vp, (off_t)page, (off_t)(page + PAGE_SIZE), NULL, UBC_INVALIDATE);
		}
	}
}

/*
 * Two parts of configd, EAPOLController (company Wi-Fi logins) and CaptiveNetworkSupport (hotel login pages), are in 26B131
 * for Apple's chips only. launchd still holds their service names for configd, so a question to them waits for ever:
 * airportd asks the first one before every join. Their names in the shared cache's client libraries are changed here to
 * ones nobody has registered, and the libraries answer "not there" at once. blade-absent=0 leaves them alone.
 */
static const uint8_t blade_cache02_cdhash[CS_CDHASH_LEN] = {
	0x06, 0x40, 0x74, 0x72, 0x9c, 0x57, 0x6c, 0xb0, 0x53, 0x23, 0xb7, 0xb5, 0xca, 0xe7, 0x67, 0x18, 0x0e, 0x3e, 0x24, 0x9d
};
static const uint8_t blade_cache03_cdhash[CS_CDHASH_LEN] = {
	0xce, 0xe0, 0xde, 0x71, 0xf0, 0x0b, 0xbb, 0x15, 0x38, 0x71, 0x3f, 0x58, 0x6e, 0xef, 0x7f, 0xfe, 0x63, 0xf9, 0xcd, 0xbf
};
static const struct blade_bt_change blade_absent_eapol[] = {
	{0x14098e9d, 6, "roller", "absent", "EAPOLController"},
};
static const struct blade_bt_change blade_absent_captive[] = {
	{0x23286646, 6, "upport", "absent", "CaptiveNetworkSupport"},
};

static void
blade_absent(const struct cs_blob *blob, const struct blade_bt_change *c, memory_object_offset_t page_offset, const void *data)
{
	static int wanted = -1;
	const uint64_t at = (uint64_t)blob->csb_base_offset + c->at;

	if ((at & ~(uint64_t)PAGE_MASK) != page_offset) {
		return;
	}
	if (wanted < 0) {
		int value = 1;
		wanted = !PE_parse_boot_argn("blade-absent", &value, sizeof(value)) || value != 0;
	}
	if (wanted) {
		uint8_t *text = (uint8_t *)(uintptr_t)data + (at & PAGE_MASK);
		const bool known = bcmp(text, c->was, c->size) == 0;
		if (known) {
			memcpy(text, c->now, c->size);
		}
		blade_say("blade-absent %s %s\n", c->what, known ? "changed" : "NOT changed, unexpected text");
	}
}

/* The library cache's two pages that decide which apps may be opened, and the two that name absent helpers (darwin27/opener.h).
 * Only with the translator; blade-opener=0 and blade-absent=0 leave them. */
static void
blade_opener(struct cs_blob *blob, memory_object_offset_t page_offset, const void *data)
{
	static const char cache[] = "com.apple.dyld.cache.x86_64";
	static int wanted = -1, absent = 1, told[4];
	static memory_object_offset_t found[4];         /* read again only when the page was thrown out */
	const char *name;

	if (wanted < 0) {
		int on = 0, opener = 1;
		(void)PE_parse_boot_argn("blade-opener", &opener, sizeof(opener));
		(void)PE_parse_boot_argn("blade-absent", &absent, sizeof(absent));
		wanted = PE_parse_boot_argn("blade-translator", &on, sizeof(on)) && on == 1 ? (opener != 0 ? 3 : 0) | (absent != 0 ? 12 : 0) : 0;
	}
	if (!wanted || blob == NULL || (name = csblob_get_identity(blob)) == NULL || strncmp(name, cache, sizeof(cache) - 1) != 0) {
		return;
	}
	for (int k = 0; k < 4; k++) {
		if ((wanted >> k & 1) == 0 || (told[k] && page_offset != found[k])) {
			continue;
		}
		uint8_t *page = (uint8_t *)(uintptr_t)data;
		const int at = k == 0 ? blade_opener_page(page, PAGE_SIZE) : k == 1 ? blade_search_page(page, PAGE_SIZE) : blade_absent_page(page, PAGE_SIZE, k - 2);
		if (at >= 0 && !told[k]) {
			found[k] = page_offset;
			told[k] = 1;
			static const char *const what[4] = {"apps may be opened", "apps may be found", "EAPOLController absent", "CaptiveNetworkSupport absent"};
			blade_say("blade-opener: %s (page %#llx + %#x)\n", what[k], page_offset, at);
		}
	}
}

/* `data` is the kernel's writable view of the page, which is busy and locked here and not yet mapped by the program. */
static void
blade_bluetooth(vnode_t vp, struct cs_blob *blobs, memory_object_offset_t page_offset, const void *data)
{
	static int wanted = -1;

	blade_opener(blobs, page_offset, data);
	for (struct cs_blob *blob = blobs; blob != NULL; blob = blob->csb_next) {
		if (bcmp(blob->csb_cdhash, blade_cache02_cdhash, sizeof(blade_cache02_cdhash)) == 0) {
			blade_absent(blob, blade_absent_eapol, page_offset, data);
			return;
		}
		if (bcmp(blob->csb_cdhash, blade_cache03_cdhash, sizeof(blade_cache03_cdhash)) == 0) {
			blade_absent(blob, blade_absent_captive, page_offset, data);
			return;
		}
		uint32_t build = 0;
		while (build < sizeof(blade_bt_builds) / sizeof(blade_bt_builds[0]) &&
		    bcmp(blob->csb_cdhash, blade_bt_builds[build].cdhash, CS_CDHASH_LEN) != 0) {
			build++;
		}
		if (blob->csb_cpu_type != CPU_TYPE_X86_64 || build == sizeof(blade_bt_builds) / sizeof(blade_bt_builds[0])) {
			continue;
		}
		if (wanted < 0) {
			int value = 1;
			wanted = !PE_parse_boot_argn("blade-bt", &value, sizeof(value)) || value != 0;
		}
		for (uint32_t i = 0; wanted && i < blade_bt_builds[build].count; i++) {
			const struct blade_bt_change *c = &blade_bt_builds[build].changes[i];
			const uint64_t at = (uint64_t)blob->csb_base_offset + c->at;
			if ((at & ~(uint64_t)PAGE_MASK) != page_offset) {
				continue;
			}
			uint8_t *code = (uint8_t *)(uintptr_t)data + (at & PAGE_MASK);
			const bool known = bcmp(code, c->was, c->size) == 0;
			if (known) {
				memcpy(code, c->now, c->size);
				blade_bt_remember(vp, page_offset);
			}
			static uint32_t told;           /* the pages come back often; the first time each is enough */
			if (known && (told & 1u << i) != 0) {
				continue;
			}
			told |= 1u << i;
			blade_say("blade-bt bluetoothd %s %s\n", c->what, known ? "changed" : "NOT changed, unexpected code");
		}
		return;
	}
}

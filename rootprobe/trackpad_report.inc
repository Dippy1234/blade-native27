// blade-trackpad-report=1: before the first WindowServer starts, show on the screen how far the trackpad's drivers came.
// The owner photographs it. Reads the registry and the message buffer and asks the firmware's ACPI methods; only when no
// Voodoo HID device exists does it also ask the trackpad itself, on the controller that is then idle.
#include <sys/msgbuf.h>
#undef API_DEPRECATED_WITH_REPLACEMENT
#define API_DEPRECATED_WITH_REPLACEMENT(...)
#include <IOKit/acpi/IOACPIPlatformDevice.h>
#include "i2c_hid.h"

static void
blade_pad_messages(void)
{
	static const char *const words[] = {"Voodoo", "voodoo", "TPD0", "ELAN", "Multitouch", "TopCase", "enumerated"};
	static const char *const noise[] = {"]: pad ", "joinAggress", "childPublished", "VoodooGPIO", "Failed to get property"};
	size_t size = (size_t) msgbufp->msg_size, used = 0;
	unsigned shown = 0;
	char line[200];
	long at = msgbufp->msg_bufx;
	for (size_t i = 0; i < size; i++) {
		char c = msgbufp->msg_bufc[((size_t) at + i) % size];
		if (c && c != '\n') {
			if (used < 170) {
				line[used++] = c >= 32 && c < 127 ? c : ' ';
			}
			continue;
		}
		line[used] = 0;
		used = 0;
		// Our own lines begin with "pad ", so a second report does not repeat the first.
		bool ours = !strncmp(line, "pad ", 4), wanted = false;
		for (const char *word : noise) {
			ours |= strnstr(line, word, sizeof(line)) != nullptr;
		}
		for (const char *word : words) {
			wanted |= strnstr(line, word, sizeof(line)) != nullptr;
		}
		if (wanted && !ours && shown < 34) {
			shown++;
			IOLog("pad | %s\n", line);
		}
	}
	IOLog("pad %u messages\n", shown);
}

static void
blade_pad_object(const char *method, IOReturn status, OSObject *value)
{
	char text[3 * 72 + 1] = "";
	if (OSNumber *number = OSDynamicCast(OSNumber, value)) {
		snprintf(text, sizeof(text), "%#llx", number->unsigned64BitValue());
	} else if (OSData *data = OSDynamicCast(OSData, value)) {
		const uint8_t *bytes = (const uint8_t *) data->getBytesNoCopy();
		for (unsigned i = 0; bytes && i < data->getLength() && i < 72; i++) {
			snprintf(text + 3 * i, 4, "%02x ", bytes[i]);
		}
	} else if (value) {
		snprintf(text, sizeof(text), "a %s", value->getMetaClass()->getClassName());
	}
	IOLog("pad   %s: %#x %s\n", method, status, text);
}

static void
blade_pad_acpi(IORegistryEntry *entry)
{
	// 3CDFF6F7-4267-4555-AD05-B30A3D8938DE, the question for the HID descriptor's register
	static const uint8_t hid_guid[16] = {0xf7, 0xf6, 0xdf, 0x3c, 0x67, 0x42, 0x55, 0x45, 0xad, 0x05, 0xb3, 0x0a, 0x3d, 0x89, 0x38, 0xde};
	OSObject *name = entry->copyProperty("name"), *compatible = entry->copyProperty("compatible");
	OSData *n = OSDynamicCast(OSData, name), *c = OSDynamicCast(OSData, compatible);
	IOLog("pad  ACPI %s name %.16s compatible %.16s\n", entry->getName(), n ? (const char *) n->getBytesNoCopy() : "-",
	    c ? (const char *) c->getBytesNoCopy() : "-");
	OSSafeReleaseNULL(name);
	OSSafeReleaseNULL(compatible);
	if (!entry->metaCast("IOACPIPlatformDevice")) {
		return;
	}
	IOACPIPlatformDevice *device = (IOACPIPlatformDevice *) entry;
	static const char *const methods[] = {"_STA", "_CRS"};
	for (const char *method : methods) {
		OSObject *value = nullptr;
		IOReturn status = device->evaluateObject(method, &value, nullptr, 0, 0);
		blade_pad_object(method, status, value);
		OSSafeReleaseNULL(value);
	}
	OSObject *value = nullptr;
	OSObject *arguments[4] = {OSData::withBytes(hid_guid, 16), OSNumber::withNumber(1, 32), OSNumber::withNumber(1, 32),
		                  OSArray::withCapacity(1)};
	IOReturn status = device->evaluateObject("_DSM", &value, arguments, 4, 0);
	blade_pad_object("_DSM", status, value);
	OSSafeReleaseNULL(value);
	for (OSObject *argument : arguments) {
		OSSafeReleaseNULL(argument);
	}
}

static IOService *
blade_pad_first(const char *name, unsigned *count)
{
	IOService *first = nullptr;
	OSDictionary *match = IOService::serviceMatching(name);
	OSIterator *found = match ? IOService::getMatchingServices(match) : nullptr;
	*count = 0;
	while (IOService *service = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr) {
		if ((*count)++ == 0) {
			first = service;
			first->retain();
		}
	}
	OSSafeReleaseNULL(found);
	OSSafeReleaseNULL(match);
	return first;
}

static void
blade_pad_direct(IOService *pci)
{
	IODeviceMemory *bar = pci->getDeviceMemoryWithIndex(0);
	IOMemoryMap *map = bar ? bar->map(kIOMapInhibitCache) : nullptr;
	if (!map || map->getLength() < 0x208) {
		IOLog("pad direct: no registers\n");
		OSSafeReleaseNULL(map);
		return;
	}
	blade_i2c bus = {};
	bus.context = (void *) map->getVirtualAddress();
	bus.read = [](void *base, uint32_t offset) -> uint32_t { return *(volatile uint32_t *) ((char *) base + offset); };
	bus.write = [](void *base, uint32_t offset, uint32_t value) { *(volatile uint32_t *) ((char *) base + offset) = value; };
	bus.pause = [](void *) { IOSleep(1); };
	uint32_t type = bus.read(bus.context, IC_COMP_TYPE);
	int ready = blade_i2c_setup(&bus), one = 0, two = 0;
	if (ready) {
		one = blade_pad_at(&bus, 0x15, 1);
		two = one ? 0 : blade_pad_at(&bus, 0x15, 0x20);
	}
	IOLog("pad direct: controller type %x ready %d, trackpad at 0x15 register 1: %s, register 0x20: %s\n", type, ready,
	    one ? "YES" : "no", two ? "YES" : "no");
	map->release();
}

static void
blade_pad_text(IORegistryEntry *entry, const char *key)
{
	OSObject *value = entry->copyProperty(key);
	OSString *text = OSDynamicCast(OSString, value);
	if (text) {
		IOLog(" %.30s", text->getCStringNoCopy());
	}
	OSSafeReleaseNULL(value);
}

// Every input device, what kind it is (1:2 a mouse, 1:6 a keyboard), and how many reports it has sent so far.
static void
blade_pad_inputs(void)
{
	static const char *const classes[] = {"IOHIDDevice", "IOHIDInterface", "IOHIDEventService"};
	for (const char *name : classes) {
		OSDictionary *match = IOService::serviceMatching(name);
		OSIterator *found = match ? IOService::getMatchingServices(match) : nullptr;
		while (IOService *service = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr) {
			uint64_t vendor = 0, product = 0, page = 0, usage = 0;
			blade_number(service, "VendorID", &vendor);
			blade_number(service, "ProductID", &product);
			blade_number(service, "PrimaryUsagePage", &page);
			blade_number(service, "PrimaryUsage", &usage);
			IOLog("pad %s %04llx:%04llx kind %llx:%llx", service->getMetaClass()->getClassName(), vendor, product, page, usage);
			blade_pad_text(service, "Product");
			if (service->getBusyState()) {      // asking it could wait for ever too
				IOLog(" BUSY\n");
				continue;
			}
			OSObject *state = service->copyProperty("DebugState");
			OSSerialize *out = state ? OSSerialize::withCapacity(4096) : nullptr;
			const char *count = out && state->serialize(out) ? strnstr(out->text(), "InputReportCount", out->getLength()) : nullptr;
			count = count ? strnstr(count, "\">", 60) : nullptr;
			if (count) {
				IOLog(" reports %.12s", count + 2);
			}
			IOLog("\n");
			OSSafeReleaseNULL(out);
			OSSafeReleaseNULL(state);
		}
		OSSafeReleaseNULL(found);
		OSSafeReleaseNULL(match);
	}
}

extern "C" void
blade_trackpad_report(void)
{
	static const char *const steps[] = {"VoodooI2CServices", "VoodooI2CPCIController", "VoodooI2CControllerDriver",
		                            "VoodooI2CDeviceNub", "VoodooI2CHIDDevice", "VoodooI2CPrecisionTouchpadHIDEventDriver",
		                            "VoodooI2CMultitouchInterface", "VoodooInput", "VoodooInputSimulatorDevice",
		                            "AppleMultitouchTrackpadHIDEventDriver", "AppleMultitouchDevice"};
	static uint32_t once;
	uint32_t enabled = 0;
	if (!PE_parse_boot_argn("blade-trackpad-report", &enabled, sizeof(enabled)) || !enabled ||
	    __atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
		return;
	}
	for (unsigned waited = 0; waited < 15; waited++) {      // the trackpad's own reset may take 12 seconds
		unsigned ready;
		IOService *pad = blade_pad_first("AppleMultitouchTrackpadHIDEventDriver", &ready);
		OSSafeReleaseNULL(pad);
		if (ready) {
			return;         // all drivers are there: nothing to report
		}
		IOSleep(1000);
	}
	bool complete = false;
	for (unsigned round = 0; round < 5 && !complete; round++) {
		unsigned count, hid;
		IOLog("\npad ===== Blade trackpad report %u of 5 =====\n", round + 1);
		blade_pad_messages();
		for (const char *step : steps) {
			IOService *service = blade_pad_first(step, &count);
			IOLog("pad %s: %s\n", step, count ? "yes" : "NO");
			OSSafeReleaseNULL(service);
			complete = count && !strcmp(step, "AppleMultitouchTrackpadHIDEventDriver") ? true : complete;
		}
		blade_pad_inputs();
		IOService *device = blade_pad_first("VoodooI2CHIDDevice", &hid);
		OSSafeReleaseNULL(device);
		OSDictionary *match = IOService::serviceMatching("IOPCIDevice");
		OSString *number = OSString::withCString("0x43e88086");
		match->setObject("IOPCIMatch", number);
		number->release();
		OSIterator *found = IOService::getMatchingServices(match);
		IOService *pci = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr;
		if (!pci) {
			IOLog("pad PCI 8086:43e8: NOT FOUND\n");
		} else {
			OSObject *path = pci->copyProperty("acpi-path");
			OSString *text = OSDynamicCast(OSString, path);
			IORegistryEntry *controller = text ? IORegistryEntry::fromPath(text->getCStringNoCopy()) : nullptr;
			const IORegistryPlane *plane = IORegistryEntry::getPlane("IOACPIPlane");
			IOLog("pad PCI 8086:43e8 state %x, %s\n", (unsigned) pci->getState(), text ? text->getCStringNoCopy() : "no acpi-path");
			OSIterator *children = controller && plane ? controller->getChildIterator(plane) : nullptr;
			while (IORegistryEntry *child = children ? OSDynamicCast(IORegistryEntry, children->getNextObject()) : nullptr) {
				blade_pad_acpi(child);
			}
			OSSafeReleaseNULL(children);
			OSSafeReleaseNULL(controller);
			OSSafeReleaseNULL(path);
			if (!hid) {     // each time: only the last report may be in the photo
				blade_pad_direct(pci);
			}
		}
		OSSafeReleaseNULL(found);
		OSSafeReleaseNULL(match);
		IOLog("pad PHOTOGRAPH THIS SCREEN. The login screen follows by itself (about a minute).\n");
		IOSleep(12000);
	}
}

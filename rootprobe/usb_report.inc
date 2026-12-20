// Printed when the external volume never appears. Only reads: registry, message
// buffer, xHCI and IOMMU status registers. One photo should show where USB stopped.
#include <IOKit/IODeviceMemory.h>
#include <sys/msgbuf.h>
extern "C" vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);

static bool
blade_number(IORegistryEntry *entry, const char *key, uint64_t *out)
{
	OSObject *obj = entry->copyProperty(key);
	OSNumber *num = OSDynamicCast(OSNumber, obj);
	OSData *data = OSDynamicCast(OSData, obj);
	bool ok = num || (data && data->getLength() && data->getLength() <= 8);
	if (num) {
		*out = num->unsigned64BitValue();
	} else if (ok) {
		*out = 0;
		memcpy(out, data->getBytesNoCopy(), data->getLength());
	}
	OSSafeReleaseNULL(obj);
	return ok;
}

static void
blade_tree(IORegistryEntry *node, unsigned depth, unsigned *budget)
{
	static const char *const keys[] = {"port", "port-status", "UsbConnector", "idVendor", "idProduct", "Device Speed",
		                           "kUSBWakePortCurrentLimit", "kUSBFailedRequestedPower", "kUSBCurrentConfiguration",
		                           "bInterfaceProtocol", "bAlternateSetting"};
	OSIterator *children = node->getChildIterator(gIOServicePlane);
	IORegistryEntry *child = children ? OSDynamicCast(IORegistryEntry, children->getNextObject()) : nullptr;
	uint64_t value;
	if (*budget && depth < 24) {
		--*budget;
		char extra[200];
		size_t used = 0;
		extra[0] = 0;
		for (const char *key : keys) {
			if (used < sizeof(extra) - 48 && blade_number(node, key, &value)) {
				used += scnprintf(extra + used, sizeof(extra) - used, " %s=%llx", key, value);
			}
		}
		IOService *service = OSDynamicCast(IOService, node);
		const char *location = node->getLocation();
		IOLog("%*s%s %s@%s state %x busy %u%s\n", (int) depth * 2, "", node->getMetaClass()->getClassName(), node->getName(),
		    location ? location : "", service ? (unsigned) service->getState() : 0, service ? service->getBusyState() : 0, extra);
	}
	for (; child && depth < 24; child = OSDynamicCast(IORegistryEntry, children->getNextObject())) {
		blade_tree(child, depth + 1, budget);
	}
	OSSafeReleaseNULL(children);
}

static void
blade_xhci(IOService *pci)
{
	IODeviceMemory *bar = pci->getDeviceMemoryWithIndex(0);
	IOMemoryMap *map = bar ? bar->map(kIOMapInhibitCache | kIOMapReadOnly) : nullptr;
	if (!map || map->getLength() < 0x1000) {
		IOLog("%s: no registers\n", pci->getName());
		OSSafeReleaseNULL(map);
		return;
	}
	uint64_t base = map->getVirtualAddress(), length = map->getLength();
	auto read = [&](uint64_t offset) -> uint32_t {
		return offset + 4 <= length ? *(volatile uint32_t *) (base + offset) : 0xeeeeeeee;
	};
	uint64_t op = read(0) & 0xff, run = (read(0x18) & ~31u) + 0x20;
	unsigned ports = read(4) >> 24;
	IOLog("%s@%s xHCI cmd %x sts %x config %x iman %x erdp %x%08x ports %u:", pci->getName(),
	    pci->getLocation() ? pci->getLocation() : "", read(op), read(op + 4), read(op + 0x38), read(run), read(run + 0x1c),
	    read(run + 0x18), ports);
	for (unsigned i = 0; i < ports && ports < 64; i++) {
		IOLog(" %x", read(op + 0x400 + 16 * i));
	}
	IOLog("\n");
	map->release();
}

static void
blade_messages(void)
{
	static const char *const words[] = {"USB", "usb", "XHC", "SCSI", "MassStorage", "apfs", "IOMedia", "FileSystemDriver", "boot-uuid"};
	const int size = msgbufp->msg_size, limit = 30;
	char *copy = (char *) IOMallocData(size + 1);
	int start = msgbufp->msg_bufx, lines = 0, at;
	if (!copy || start < 0 || start >= size) {
		return;
	}
	memcpy(copy, msgbufp->msg_bufc + start, size - start);
	memcpy(copy + size - start, msgbufp->msg_bufc, start);
	copy[size] = 0;
	for (int i = 0; i < size; i++) {
		if (!copy[i]) {
			copy[i] = '\n';
		}
	}
	auto wanted = [&](char *line) {
		if (strnstr(line, "createPorts", 400) || strnstr(line, "joinAggress", 400) || strnstr(line, "childPublished", 400)) {
			return false;
		}
		for (const char *word : words) {
			if (strnstr(line, word, 400)) {
				return true;
			}
		}
		return false;
	};
	// Newest last: walk back to the start of the last `limit` matching lines.
	for (at = size; at > 0 && lines < limit;) {
		copy[at] = 0;
		int end = at;
		while (at > 0 && copy[at - 1] != '\n') {
			at--;
		}
		if (end > at && wanted(copy + at)) {
			lines++;
		} else {
			memset(copy + at, 0, end - at);
		}
		if (at > 0) {
			at--;
		}
	}
	for (int i = at; i < size; i++) {
		if (copy[i] && (i == at || !copy[i - 1])) {
			IOLog("> %.200s\n", copy + i);
		}
	}
	IOFreeData(copy, size + 1);
}

static void
blade_text(IORegistryEntry *entry, const char *key)
{
	OSObject *obj = entry->copyProperty(key);
	OSString *str = OSDynamicCast(OSString, obj);
	IOService *service = OSDynamicCast(IOService, obj);
	IOLog(" %s=%s", key, str ? str->getCStringNoCopy() : service ? service->getName() : obj ? "(set)" : "(none)");
	OSSafeReleaseNULL(obj);
}

// Who asked for the boot volume, and what each APFS volume calls itself.
static void
blade_boot_volume(void)
{
	IOService *resources = IOService::getResourceService();
	IOLog("IOResources");
	blade_text(resources, "IOBSD");
	blade_text(resources, "boot-uuid");
	blade_text(resources, "boot-uuid-media");
	IOLog(" state %x busy %u\n ", (unsigned) resources->getState(), resources->getBusyState());
	// A driver that never returns from start() holds up every later one here.
	OSIterator *clients = resources->getClientIterator();
	while (IOService *client = clients ? OSDynamicCast(IOService, clients->getNextObject()) : nullptr) {
		IOLog(" %s:%x/%u", client->getName(), (unsigned) client->getState(), client->getBusyState());
	}
	OSSafeReleaseNULL(clients);
	IOLog("\n");
	static const char *const names[] = {"AppleFileSystemDriver", "AppleAPFSVolume"};
	static const char *const keys[] = {"BSD Name", "UUID", "Content Hint"};
	for (const char *name : names) {
		OSDictionary *match = IOService::serviceMatching(name);
		OSIterator *found = match ? IOService::getMatchingServices(match) : nullptr;
		while (IOService *service = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr) {
			IOLog("%s state %x", service->getName(), (unsigned) service->getState());
			for (const char *key : keys) {
				blade_text(service, key);
			}
			IOLog("\n");
		}
		OSSafeReleaseNULL(found);
		OSSafeReleaseNULL(match);
	}
}

static void __attribute__((noreturn))
blade_usb_report(void)
{
	blade_messages();
	// Remapping units listed in the Blade's DMAR table; absent ones read as ones.
	static const vm_offset_t units[] = {0xfed90000, 0xfed84000, 0xfed86000, 0xfed91000};
	for (vm_offset_t unit : units) {
		vm_offset_t regs = ml_io_map(unit, 4096);
		IOLog("IOMMU %lx status %x faults %x protected %x; ", unit, *(volatile uint32_t *) (regs + 0x1c),
		    *(volatile uint32_t *) (regs + 0x34), *(volatile uint32_t *) (regs + 0x64));
	}
	IOLog("\n");
	OSDictionary *match = IOService::serviceMatching("IOPCIDevice");
	OSIterator *devices = match ? IOService::getMatchingServices(match) : nullptr;
	unsigned budget = 45;
	while (IOService *pci = devices ? OSDynamicCast(IOService, devices->getNextObject()) : nullptr) {
		uint64_t code = 0;
		if (blade_number(pci, "class-code", &code) && (code & 0xffffff) == 0x0c0330) {
			blade_xhci(pci);
			blade_tree(pci, 0, &budget);
		}
	}
	OSSafeReleaseNULL(devices);
	OSSafeReleaseNULL(match);
	blade_boot_volume();
#ifdef BLADE_LAUNCHD
	blade_stuck_drivers(true);
#endif
	// No panic here: its report would push this off the screen.
	IOLog("Blade Native 27: external volume timeout. Photograph this whole screen, then hold power.\n");
	for (;;) {
		IOSleep(60000);
	}
}

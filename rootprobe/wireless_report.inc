// For the boot log: what is on USB, and what the owner's two wireless drivers publish about themselves. Only reads.
extern "C" void blade_say(const char *format, ...);

static void
blade_wireless_values(IORegistryEntry *entry, const char *only)
{
	OSDictionary *all = entry->dictionaryWithProperties();
	OSCollectionIterator *keys = all ? OSCollectionIterator::withCollection(all) : nullptr;
	while (OSObject *next = keys ? keys->getNextObject() : nullptr) {
		OSSymbol *key = OSDynamicCast(OSSymbol, next);
		if (!key || strncmp(key->getCStringNoCopy(), only, strlen(only)) != 0) {
			continue;
		}
		OSObject *value = all->getObject(key);
		if (OSNumber *number = OSDynamicCast(OSNumber, value)) {
			blade_say("blade-wireless   %s = %#llx\n", key->getCStringNoCopy(), number->unsigned64BitValue());
		} else if (OSString *text = OSDynamicCast(OSString, value)) {
			blade_say("blade-wireless   %s = %.440s\n", key->getCStringNoCopy(), text->getCStringNoCopy());
		} else if (OSBoolean *flag = OSDynamicCast(OSBoolean, value)) {
			blade_say("blade-wireless   %s = %s\n", key->getCStringNoCopy(), flag->getValue() ? "yes" : "no");
		}
	}
	OSSafeReleaseNULL(keys);
	OSSafeReleaseNULL(all);
}

static void
blade_wireless_class(const char *name, const char *only)
{
	OSDictionary *match = IOService::serviceMatching(name);
	OSIterator *found = match ? IOService::getMatchingServices(match) : nullptr;
	unsigned count = 0;
	while (IORegistryEntry *entry = found ? OSDynamicCast(IORegistryEntry, found->getNextObject()) : nullptr) {
		const char *at = entry->getLocation();
		++count;
		blade_say("blade-wireless %s %s@%s\n", name, entry->getName(), at ? at : "");
		blade_wireless_values(entry, only);
	}
	if (!count) {
		blade_say("blade-wireless %s: none\n", name);
	}
	OSSafeReleaseNULL(found);
	OSSafeReleaseNULL(match);
}

extern "C" void blade_wireless_report(const char *when);
extern "C" void
blade_wireless_report(const char *when)
{
	blade_say("blade-wireless report: %s\n", when);
	blade_wireless_class("IOUSBHostDevice", "id");          // idVendor, idProduct
	blade_wireless_class("IntelBluetoothFirmware", "F");    // FirmwareLoaded
	blade_wireless_class("IOPCIEDeviceWrapper", "AirportItlwm-");
	blade_wireless_class("AirportItlwm", "AirportItlwm-");
}

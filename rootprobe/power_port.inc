// The chipset's power register (PM1a control), from the firmware's FACP table as the ACPI driver published it. 0 if unknown.
extern "C" uint32_t
blade_power_port(void)
{
	uint32_t port = 0;
	OSDictionary *match = IOService::serviceMatching("AppleACPIPlatformExpert");
	OSIterator *found = match ? IOService::getMatchingServices(match) : nullptr;
	IOService *platform = found ? OSDynamicCast(IOService, found->getNextObject()) : nullptr;
	OSObject *property = platform ? platform->copyProperty("ACPI Tables") : nullptr;
	OSDictionary *tables = OSDynamicCast(OSDictionary, property);
	OSData *table = tables ? OSDynamicCast(OSData, tables->getObject("FACP")) : nullptr;
	if (table && table->getLength() >= 68 && !memcmp(table->getBytesNoCopy(), "FACP", 4)) {
		memcpy(&port, (const uint8_t *)table->getBytesNoCopy() + 64, sizeof(port));
		if (port < 0x400 || port > 0xfffc) {
			port = 0;
		}
	}
	OSSafeReleaseNULL(property);
	OSSafeReleaseNULL(found);
	OSSafeReleaseNULL(match);
	return port;
}

// Before AppleACPIPlatform starts. See blade_dsdt.h.
#include "blade_dsdt.h"
#include <i386/machine_routines.h>

static void
blade_trackpad(void)
{
	const BladeMemory memory = {
		[](uint64_t at) -> uint8_t { return (uint8_t) ml_phys_read_byte_64(at); },
		[](uint64_t at, uint8_t value) { ml_phys_write_byte_64(at, value); },
	};
	IORegistryEntry *entry = IORegistryEntry::fromPath("/efi/configuration-table/8868E871-E4F1-11D3-BC22-0080C73C8881",
	    gIODTPlane);
	OSObject *object = entry ? entry->copyProperty("table") : nullptr;
	OSData *data = OSDynamicCast(OSData, object);
	uint64_t rsdp = 0;
	if (data && data->getLength() == sizeof(rsdp)) {
		memcpy(&rsdp, data->getBytesNoCopy(), sizeof(rsdp));
	}
	const char *problem = blade_list_trackpad(memory, rsdp);
	IOLog("Blade Native 27: firmware trackpad entry (TPD0) %s\n", problem ? problem : "switched on");
	OSSafeReleaseNULL(object);
	OSSafeReleaseNULL(entry);
}

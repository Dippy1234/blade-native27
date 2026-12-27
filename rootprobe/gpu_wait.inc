/*
 * WindowServer starts drawing only when AppleGPUWrangler says that every graphics chip is there (GPUWranglerWaitForPublish, at most 60 seconds).
 * A chip counts once a driver has published an accelerator and its screens. The laptop's NVIDIA chip never does that: it stays switched off until a
 * chosen program asks for it, through a driver of its own. So every start stood still for those 60 seconds (seven of seven, 2026-12-27).
 * The kext's only IORecursiveLockSleepDeadline comes here (tools/collection_probe.py). An NVIDIA chip without an accelerator gets the mark that
 * a chip signed off gets ("ejected", 8): inside the kext only this wait looks at it, but a program that asks for that chip's flags can see it. All others are waited for as ever. boot-arg blade-gpu-wait=1: as Apple has it.
 * The places in Apple's object are those of the 25G342 kext (tests/test_gpu_wait.py reads them out of it).
 */
enum : uint32_t { WRANGLER_FLAGS = 0x24, WRANGLER_PCI = 0x70, WRANGLER_ACCELERATOR = 0x88,
	WRANGLER_DONE = 0xc100000d, WRANGLER_OUTSIDE = 2, WRANGLER_SIGNED_OFF = 8 };

extern "C" int blade_wrangler_wait(IORecursiveLock *lock, void *list, AbsoluteTime deadline, UInt32 how);
extern "C" int
blade_wrangler_wait(IORecursiveLock *lock, void *list, AbsoluteTime deadline, UInt32 how)
{
	char word[8];
	uint32_t as_apple = PE_parse_boot_argn("-v", word, sizeof(word));     // Diagnose Mode waits as Apple does
	bool changed = false;

	PE_parse_boot_argn("blade-gpu-wait", &as_apple, sizeof(as_apple));
	OSArray *chips = as_apple || !list ? nullptr : OSDynamicCast(OSArray, *(OSObject **)list);
	for (unsigned i = 0; chips && i < chips->getCount(); i++) {
		OSObject *chip = chips->getObject(i);
		const OSMetaClass *kind = chip ? chip->getMetaClass() : nullptr;
		if (!kind || strcmp(kind->getClassName(), "AppleGPUWrangler_GPU")) {
			continue;
		}
		uint32_t *flags = (uint32_t *)((uint8_t *)chip + WRANGLER_FLAGS);
		IORegistryEntry *pci = *(IORegistryEntry **)((uint8_t *)chip + WRANGLER_PCI);
		if ((*flags & (WRANGLER_DONE | WRANGLER_OUTSIDE)) || !pci || *(void **)((uint8_t *)chip + WRANGLER_ACCELERATOR)) {
			continue;
		}
		OSObject *maker = pci->copyProperty("vendor-id");
		OSData *id = OSDynamicCast(OSData, maker);
		if (id && id->getLength() >= 2 && *(const uint16_t *)id->getBytesNoCopy() == 0x10de) {
			*flags |= WRANGLER_SIGNED_OFF;
			changed = true;
		}
		OSSafeReleaseNULL(maker);
	}
	if (changed) {
		blade_say("blade-gpu: macOS does not wait for the NVIDIA chip, which is off\n");
		return THREAD_AWAKENED;                 // the kext looks at its list again
	}
	return IORecursiveLockSleepDeadline(lock, list, deadline, how);
}

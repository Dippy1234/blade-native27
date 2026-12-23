// SPDX-License-Identifier: GPL-2.0-only
// BladeTouch: the Surface Laptop Studio's screen as a real touch screen (HID usage 0x0D/0x04), not a trackpad.
// SurfaceTHC reads the panel and hands every frame's fingers to its "VoodooInput Instance" as message 12345. This takes
// VoodooInput's place there (a higher probe score on that one device; the trackpad keeps VoodooInput) and gives the
// fingers to Apple's IOHIDEventDriver as an ordinary HID touch screen. WindowServer's direct touch then needs the
// display's UUID on that driver ("displayUUID"), which tools/touch_kext.py puts in its personality.
// Boot argument blade-touch=0: this stays away and VoodooInput's trackpad comes back.
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/hid/IOHIDDevice.h>
#include <IOKit/hid/IOHIDKeys.h>
#include <pexpert/pexpert.h>
#include "touch_report.h"

class BladeTouch : public IOHIDDevice {
	OSDeclareDefaultStructors(BladeTouch)
	IOService *fPanel = nullptr;
	IOBufferMemoryDescriptor *fReport = nullptr;
	TouchReport fLast = {};
	uint32_t fSent = 0;
	void deliver(const TouchReport &report);
public:
	IOService *probe(IOService *provider, SInt32 *score) override;
	bool start(IOService *provider) override;
	void stop(IOService *provider) override;
	void free() override;
	IOReturn message(UInt32 type, IOService *provider, void *argument) override;
	IOReturn newReportDescriptor(IOMemoryDescriptor **descriptor) const override;
	IOReturn getReport(IOMemoryDescriptor *, IOHIDReportType, IOOptionBits) override { return kIOReturnUnsupported; }
	IOReturn setReport(IOMemoryDescriptor *, IOHIDReportType, IOOptionBits) override { return kIOReturnSuccess; }
	OSString *newTransportString() const override { return OSString::withCString("SPI"); }
	OSString *newManufacturerString() const override { return OSString::withCString("Blade"); }
	OSString *newProductString() const override { return OSString::withCString("Surface Touch Screen"); }
	OSNumber *newVendorIDNumber() const override { return OSNumber::withNumber(0x045e, 32); }
	OSNumber *newProductIDNumber() const override { return OSNumber::withNumber(0x0c1b, 32); }
	OSNumber *newPrimaryUsagePageNumber() const override { return OSNumber::withNumber(0x0d, 32); }
	OSNumber *newPrimaryUsageNumber() const override { return OSNumber::withNumber(0x04, 32); }
	OSNumber *newLocationIDNumber() const override { return OSNumber::withNumber(0x544f5543, 32); }
};

OSDefineMetaClassAndStructors(BladeTouch, IOHIDDevice);

IOService *
BladeTouch::probe(IOService *provider, SInt32 *score)
{
	int on = 1;
	PE_parse_boot_argn("blade-touch", &on, sizeof(on));
	return on ? IOHIDDevice::probe(provider, score) : nullptr;
}

bool
BladeTouch::start(IOService *provider)
{
	fReport = IOBufferMemoryDescriptor::withCapacity(sizeof(TouchReport), kIODirectionOutIn);
	if (fReport == nullptr) {
		return false;
	}
	setProperty(kIOHIDBuiltInKey, kOSBooleanTrue);
	// Without this property IOHIDFamily refuses every in-kernel event driver that names it.
	setProperty("HIDDefaultBehavior", "");
	if (!IOHIDDevice::start(provider)) {
		return false;
	}
	// SurfaceTHC sends only to a client that has this property and holds it open.
	setProperty("VoodooInput Instance", kOSBooleanTrue);
	if (!provider->open(this)) {
		IOLog("BladeTouch: the panel is in use\n");
		IOHIDDevice::stop(provider);
		return false;
	}
	fPanel = provider;
	IOLog("BladeTouch: the panel is a touch screen\n");
	return true;
}

void
BladeTouch::stop(IOService *provider)
{
	if (fPanel) {
		deliver(TouchReport());
		fPanel->close(this);
		fPanel = nullptr;
	}
	IOHIDDevice::stop(provider);
}

void
BladeTouch::free()
{
	OSSafeReleaseNULL(fReport);
	IOHIDDevice::free();
}

IOReturn
BladeTouch::newReportDescriptor(IOMemoryDescriptor **descriptor) const
{
	*descriptor = IOBufferMemoryDescriptor::withBytes(kTouchDescriptor, sizeof(kTouchDescriptor), kIODirectionOutIn);
	return *descriptor ? kIOReturnSuccess : kIOReturnNoMemory;
}

// A finger wakes the screen and keeps it on, as a key does (our kernel's IOPMrootDomain, at most twice a second).
extern "C" void blade_root_active(void *root, IOService *device, const char *reason) __asm("__ZN14IOPMrootDomain17requestUserActiveEP9IOServicePKc");

void
BladeTouch::deliver(const TouchReport &report)
{
	fLast = report;
	fReport->writeBytes(0, &report, sizeof(report));
	handleReport(fReport, kIOHIDReportTypeInput, 0);
	if (report.count) {
		blade_root_active(IOService::getPMRootDomain(), this, "touch");
	}
}

IOReturn
BladeTouch::message(UInt32 type, IOService *provider, void *argument)
{
	if (type != kVoodooInputMessage || provider != fPanel || argument == nullptr) {
		return IOHIDDevice::message(type, provider, argument);
	}
	TouchReport next = touchReport(*static_cast<const VoodooEvent *>(argument), fLast);
	// The same picture again says nothing new, but a finger that rests must stay known: only empty frames are dropped.
	if (touchDown(next) || touchDown(fLast)) {
		deliver(next);
		if ((++fSent & 63) == 1) {
			setProperty("TouchReports", fSent, 32);
		}
	}
	return kIOReturnSuccess;
}

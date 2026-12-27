// SPDX-License-Identifier: GPL-2.0-only
// BladeTouch: the Surface Laptop Studio's screen as a real touch screen (HID usage 0x0D/0x04), not a trackpad.
// SurfaceTHC reads the panel and hands every frame's fingers to its "VoodooInput Instance" as message 12345. This takes
// VoodooInput's place there (a higher probe score on that one device; the trackpad keeps VoodooInput) and gives the
// fingers to Apple's IOHIDEventDriver as an ordinary HID touch screen. WindowServer's direct touch then needs the
// display's UUID on that driver ("displayUUID"), which tools/touch_kext.py puts in its personality.
// Our built-in screen has no EDID, and macOS gives every such screen the same UUID; when one that is there already has it (a slot for an outside
// monitor), the next one gets that UUID's MD5. So the built-in screen has one of three, and it can change while macOS runs. The touch screen is
// therefore there three times (BladeTouchTwin), each for one UUID; WindowServer drops the fingers of a UUID that is no lit screen.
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

enum { TWINS = 2 };

class BladeTouchTwin : public IOHIDDevice {
	OSDeclareDefaultStructors(BladeTouchTwin)
public:
	uint32_t fNumber = 0;                   // 2 or 3: tools/touch_kext.py's personalities know them by the name
	IOReturn newReportDescriptor(IOMemoryDescriptor **descriptor) const override;
	IOReturn getReport(IOMemoryDescriptor *, IOHIDReportType, IOOptionBits) override { return kIOReturnUnsupported; }
	IOReturn setReport(IOMemoryDescriptor *, IOHIDReportType, IOOptionBits) override { return kIOReturnSuccess; }
	OSString *newTransportString() const override { return OSString::withCString("SPI"); }
	OSString *newManufacturerString() const override { return OSString::withCString("Blade"); }
	OSString *newProductString() const override { return OSString::withCString(fNumber == 2 ? "Surface Touch Screen 2" : "Surface Touch Screen 3"); }
	OSNumber *newVendorIDNumber() const override { return OSNumber::withNumber(0x045e, 32); }
	OSNumber *newProductIDNumber() const override { return OSNumber::withNumber(0x0c1b, 32); }
	OSNumber *newPrimaryUsagePageNumber() const override { return OSNumber::withNumber(0x0d, 32); }
	OSNumber *newPrimaryUsageNumber() const override { return OSNumber::withNumber(0x04, 32); }
	OSNumber *newLocationIDNumber() const override { return OSNumber::withNumber(0x544f5543 + fNumber, 32); }
};

OSDefineMetaClassAndStructors(BladeTouchTwin, IOHIDDevice);

class BladeTouch : public IOHIDDevice {
	OSDeclareDefaultStructors(BladeTouch)
	IOService *fPanel = nullptr;
	IOBufferMemoryDescriptor *fReport = nullptr;
	TouchReport fLast = {};
	uint32_t fSent = 0;
	BladeTouchTwin *fTwins[TWINS] = {};
	IOService *fScreen = nullptr;
	uint32_t turn();
	void twins();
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
	twins();
	fPanel = provider;
	IOLog("BladeTouch: the panel is a touch screen\n");
	return true;
}

// One that does not start is left out: the panel then has touch with fewer UUIDs.
void
BladeTouch::twins()
{
	for (uint32_t i = 0; i < TWINS; i++) {
		BladeTouchTwin *twin = OSTypeAlloc(BladeTouchTwin);
		if (twin == nullptr || !twin->init()) {
			OSSafeReleaseNULL(twin);
			continue;
		}
		twin->fNumber = i + 2;
		twin->setProperty(kIOHIDBuiltInKey, kOSBooleanTrue);
		twin->setProperty("HIDDefaultBehavior", "");
		if (!twin->attach(this)) {
			twin->release();
			continue;
		}
		if (!twin->start(this)) {
			IOLog("BladeTouch: twin %u does not start\n", i + 2);
			twin->detach(this);
			twin->release();
			continue;
		}
		fTwins[i] = twin;
	}
}

void
BladeTouch::stop(IOService *provider)
{
	if (fPanel) {
		deliver(TouchReport());
		fPanel->close(this);
		fPanel = nullptr;
	}
	IOHIDDevice::stop(provider);           // the twins end with it: they are its clients
}

void
BladeTouch::free()
{
	for (BladeTouchTwin *&twin : fTwins) {
		OSSafeReleaseNULL(twin);
	}
	OSSafeReleaseNULL(fScreen);
	OSSafeReleaseNULL(fReport);
	IOHIDDevice::free();
}

IOReturn
BladeTouchTwin::newReportDescriptor(IOMemoryDescriptor **descriptor) const
{
	*descriptor = IOBufferMemoryDescriptor::withBytes(kTouchDescriptor, sizeof(kTouchDescriptor), kIODirectionOutIn);
	return *descriptor ? kIOReturnSuccess : kIOReturnNoMemory;
}

IOReturn
BladeTouch::newReportDescriptor(IOMemoryDescriptor **descriptor) const
{
	*descriptor = IOBufferMemoryDescriptor::withBytes(kTouchDescriptor, sizeof(kTouchDescriptor), kIODirectionOutIn);
	return *descriptor ? kIOReturnSuccess : kIOReturnNoMemory;
}

// A finger wakes the screen and keeps it on, as a key does (our kernel's IOPMrootDomain, at most twice a second).
extern "C" void blade_root_active(void *root, IOService *device, const char *reason) __asm("__ZN14IOPMrootDomain17requestUserActiveEP9IOServicePKc");

// How macOS turned the laptop's screen: IOGraphics keeps it there.
uint32_t
BladeTouch::turn()
{
	if (fScreen == nullptr) {
		OSDictionary *match = IOService::serviceMatching("XnuAppleIntelFramebuffer");
		fScreen = match ? IOService::copyMatchingService(match) : nullptr;      // takes the reference; kept
		OSSafeReleaseNULL(match);
	}
	OSObject *said = fScreen ? fScreen->copyProperty("IOFBTransform") : nullptr;
	OSNumber *number = OSDynamicCast(OSNumber, said);
	const uint32_t turn = number ? number->unsigned32BitValue() & 0x70 : 0;
	OSSafeReleaseNULL(said);
	return turn;
}

void
BladeTouch::deliver(const TouchReport &report)
{
	fLast = report;                         // the panel's own places: a turn in between does not lose a finger
	const TouchReport turned = touchTurned(report, turn());
	fReport->writeBytes(0, &turned, sizeof(turned));
	handleReport(fReport, kIOHIDReportTypeInput, 0);
	for (BladeTouchTwin *twin : fTwins) {
		if (twin != nullptr && !twin->isInactive()) {
			twin->handleReport(fReport, kIOHIDReportTypeInput, 0);
		}
	}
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

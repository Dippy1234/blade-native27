// SPDX-License-Identifier: GPL-2.0-only
// BladeLid: the Surface Laptop Studio's lid switch (PNP0C0D). It asks the firmware's _LID once a second, and at once when the firmware
// reports a change, and tells our kernel (IOPMrootDomain::requestUserActive in tools/root_mount.py), which puts the screen's light out and on.
// macOS itself is not told of a lid: it would ask for full sleep, which this kernel refuses. A lid that reads closed from the start is not
// believed until it has once read open. The property LidOpen shows the reading. Boot argument blade-lid=0: it stays away.
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <pexpert/pexpert.h>
#include "lid_policy.h"

// Only what is called.
class IOACPIPlatformDevice : public IOService {
public:
	IOReturn evaluateInteger(const char *name, UInt32 *result, OSObject *params[], IOItemCount count, IOOptionBits options);
};
extern "C" void blade_root_active(void *root, IOService *device, const char *reason) __asm("__ZN14IOPMrootDomain17requestUserActiveEP9IOServicePKc");

enum { kAcpiNotification = iokit_family_msg(sub_iokit_acpi, 0x10), kEveryMS = 1000, kGiveUpAfter = 10 };

class BladeLid : public IOService {
	OSDeclareDefaultStructors(BladeLid)
	IOACPIPlatformDevice *fLid = nullptr;
	IOWorkLoop *fLoop = nullptr;
	IOTimerEventSource *fTimer = nullptr;
	LidPolicy fPolicy = {};
	UInt32 fMissed = 0, fSaid = 0, fTold = 0;
	void tick(IOTimerEventSource *);
public:
	IOService *probe(IOService *provider, SInt32 *score) override;
	bool start(IOService *provider) override;
	void stop(IOService *provider) override;
	void free() override;
	IOReturn message(UInt32 type, IOService *provider, void *argument) override;
};

OSDefineMetaClassAndStructors(BladeLid, IOService);

IOService *
BladeLid::probe(IOService *provider, SInt32 *score)
{
	int on = 1;
	PE_parse_boot_argn("blade-lid", &on, sizeof(on));
	return on && provider->metaCast("IOACPIPlatformDevice") ? IOService::probe(provider, score) : nullptr;
}

bool
BladeLid::start(IOService *provider)
{
	if (!IOService::start(provider)) {
		return false;
	}
	fLid = (IOACPIPlatformDevice *)provider;
	fLoop = IOWorkLoop::workLoop();
	fTimer = IOTimerEventSource::timerEventSource(this, OSMemberFunctionCast(IOTimerEventSource::Action, this, &BladeLid::tick));
	if (fLoop == nullptr || fTimer == nullptr || fLoop->addEventSource(fTimer) != kIOReturnSuccess) {
		IOService::stop(provider);
		return false;
	}
	fTimer->setTimeoutMS(5000);
	registerService();
	return true;
}

void
BladeLid::stop(IOService *provider)
{
	if (fTimer != nullptr) {
		fTimer->cancelTimeout();
		fTimer->disable();
		fLoop->removeEventSource(fTimer);
	}
	IOService::stop(provider);
}

void
BladeLid::free()
{
	OSSafeReleaseNULL(fTimer);
	OSSafeReleaseNULL(fLoop);
	IOService::free();
}

// The firmware says that something about the lid changed: look now, on our own thread.
IOReturn
BladeLid::message(UInt32 type, IOService *provider, void *argument)
{
	if (type == (UInt32)kAcpiNotification && fTimer != nullptr) {
		fTold++;
		fTimer->setTimeoutMS(20);
		return kIOReturnSuccess;
	}
	return IOService::message(type, provider, argument);
}

void
BladeLid::tick(IOTimerEventSource *)
{
	UInt32 open = 0;
	const IOReturn r = fLid->evaluateInteger("_LID", &open, nullptr, 0, 0);
	if (r != kIOReturnSuccess) {
		if (++fMissed <= 3 || fMissed == kGiveUpAfter) {
			IOLog("blade-lid: no answer %#x, %u times\n", r, fMissed);
		}
		if (fMissed < kGiveUpAfter) {
			fTimer->setTimeoutMS(kEveryMS);
		} else {
			lidLook(&fPolicy, true);        // never leave the screen dark because the switch went silent
			blade_root_active(getPMRootDomain(), this, "blade-lid-open");
		}
		return;
	}
	fMissed = 0;
	const bool first = !fPolicy.known;
	const LidNews news = lidLook(&fPolicy, open != 0);
	if (first || news != kLidSame) {
		setProperty("LidOpen", open != 0);
		setProperty("LidReports", fTold, 32);
		if (fSaid++ < 40) {
			IOLog("blade-lid: %s%s, %u reports of the firmware\n", open ? "open" : "closed", first ? " at the start" : "", fTold);
		}
	}
	if (news == kLidClosed) {
		blade_root_active(getPMRootDomain(), this, "blade-lid-closed");
	} else if (news == kLidOpened) {
		blade_root_active(getPMRootDomain(), this, "blade-lid-open");
	}
	fTimer->setTimeoutMS(kEveryMS);
}

// SPDX-License-Identifier: GPL-2.0-only
// BladeBattery: the Surface Laptop Studio's battery for macOS. It asks the Surface's controller (through BigSurface's
// SurfaceSerialHubDriver, as the keyboard does) every five seconds and tells macOS as an IOPMPowerSource. It only reads: no
// command that changes charging is sent. Boot argument blade-battery=0: it stays away.
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/pwr_mgt/IOPM.h>
#include <IOKit/pwr_mgt/IOPMPowerSource.h>
#include <pexpert/pexpert.h>
#include "battery_math.h"

// Only what is called: group, target (1: the controller), instance, command, what to send, where the answer goes, its length.
class SurfaceSerialHubDriver : public IOService {
public:
	IOReturn getResponse(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, const UInt8 *send, UInt16 sendLength,
	    UInt8 *answer, UInt16 room, UInt16 *length);
};

enum { kGroup = 0x02, kStatus = 0x01, kDetails = 0x02, kNow = 0x03, kCharger = 0x0d };
enum { kSeconds = 5, kDetailsEvery = 60, kGiveUpAfter = 12 };

class BladeBattery : public IOPMPowerSource {
	OSDeclareDefaultStructors(BladeBattery)
	SurfaceSerialHubDriver *fHub = nullptr;
	IOWorkLoop *fLoop = nullptr;
	IOTimerEventSource *fTimer = nullptr;
	BatteryDetails fDetails = {};
	uint32_t fRate = 0, fState = 0, fRound = 0, fMissed = 0;
	bool fHaveDetails = false, fShown = false;
	bool ask(UInt8 command, void *answer, UInt16 size);
	void tick(IOTimerEventSource *);
	bool look();
	void tell(const BatteryView &view);
	void number(const char *key, long long value, unsigned bits = 32);
	void flag(const char *key, bool value);
public:
	bool init(OSDictionary *personality) override;
	IOService *probe(IOService *provider, SInt32 *score) override;
	bool start(IOService *provider) override;
	void stop(IOService *provider) override;
	void free() override;
};

OSDefineMetaClassAndStructors(BladeBattery, IOPMPowerSource);

// IOKit starts a driver with init(dictionary), but IOPMPowerSource makes its lists only in its own init(void). Without that call
// the first setPSProperty() goes through a null pointer: the panic at the start of 22 December. Calling both is safe: IOService's
// init keeps what the first call made and only takes the dictionary.
bool
BladeBattery::init(OSDictionary *personality)
{
	return IOPMPowerSource::init() && IOService::init(personality);
}

IOService *
BladeBattery::probe(IOService *provider, SInt32 *score)
{
	int on = 1;
	PE_parse_boot_argn("blade-battery", &on, sizeof(on));
	return on && provider->metaCast("SurfaceSerialHubDriver") ? IOPMPowerSource::probe(provider, score) : nullptr;
}

bool
BladeBattery::start(IOService *provider)
{
	if (!IOPMPowerSource::start(provider)) {
		return false;
	}
	fHub = (SurfaceSerialHubDriver *)provider;
	fLoop = IOWorkLoop::workLoop();
	fTimer = IOTimerEventSource::timerEventSource(this, OSMemberFunctionCast(IOTimerEventSource::Action, this, &BladeBattery::tick));
	if (fLoop == nullptr || fTimer == nullptr || fLoop->addEventSource(fTimer) != kIOReturnSuccess) {
		IOPMPowerSource::stop(provider);
		return false;
	}
	fTimer->setTimeoutMS(3000);             // macOS hears of the battery only after the first good answer
	return true;
}

void
BladeBattery::stop(IOService *provider)
{
	if (fTimer != nullptr) {
		fTimer->cancelTimeout();
		fTimer->disable();
		fLoop->removeEventSource(fTimer);   // waits for a question that is under way
	}
	IOPMPowerSource::stop(provider);
}

void
BladeBattery::free()
{
	OSSafeReleaseNULL(fTimer);
	OSSafeReleaseNULL(fLoop);
	IOPMPowerSource::free();
}

bool
BladeBattery::ask(UInt8 command, void *answer, UInt16 size)
{
	UInt8 room[128] = {};
	UInt16 length = 0;
	const IOReturn r = fHub->getResponse(kGroup, 1, 1, command, nullptr, 0, room, sizeof(room), &length);
	if (r != kIOReturnSuccess || length != size) {
		if (fMissed < 3) {
			IOLog("blade-battery: command %#x: %#x, %u bytes of %u\n", command, r, length, size);
		}
		return false;
	}
	memcpy(answer, room, size);
	return true;
}

void
BladeBattery::number(const char *key, long long value, unsigned bits)
{
	const OSSymbol *k = OSSymbol::withCString(key);
	OSNumber *n = OSNumber::withNumber((unsigned long long)value, bits);
	if (k != nullptr && n != nullptr) {
		setPSProperty(k, n);
	}
	OSSafeReleaseNULL(k);
	OSSafeReleaseNULL(n);
}

void
BladeBattery::flag(const char *key, bool value)
{
	const OSSymbol *k = OSSymbol::withCString(key);
	if (k != nullptr) {
		setPSProperty(k, value ? kOSBooleanTrue : kOSBooleanFalse);
	}
	OSSafeReleaseNULL(k);
}

// Percent of 100, as Apple's own laptops say it now; the battery's real mAh go under Apple's "Raw" names.
void
BladeBattery::tell(const BatteryView &v)
{
	setBatteryInstalled(true);
	setExternalConnected(v.external);
	setExternalChargeCapable(v.external);
	setIsCharging(v.charging);
	setCurrentCapacity(v.percent);
	setMaxCapacity(100);
	setAmperage(v.amperage);
	setVoltage(v.voltage);
	setCycleCount(v.cycles);
	setTimeRemaining(v.minutes);
	flag("FullyCharged", v.full);
	flag("AppleRawExternalConnected", v.external);
	number("InstantAmperage", v.amperage, 64);
	number("AppleRawCurrentCapacity", v.remaining);
	number("AppleRawMaxCapacity", v.capacity);
	number("DesignCapacity", v.design);
	number("AvgTimeToEmpty", v.external ? kMinutesUnknown : v.minutes);
	number("AvgTimeToFull", v.charging ? v.minutes : kMinutesUnknown);
	updateStatus();
}

bool
BladeBattery::look()
{
	uint32_t status = 0, charger = 0;
	BatteryNow now = {};
	if (!ask(kStatus, &status, sizeof(status)) || !(status & 0x10)) {       // 0x10: a battery is there
		return false;
	}
	if (!fHaveDetails || fRound % kDetailsEvery == 0) {
		BatteryDetails d = {};
		if (ask(kDetails, &d, sizeof(d))) {
			fDetails = d;
			fHaveDetails = true;
		}
	}
	if (!fHaveDetails || !ask(kNow, &now, sizeof(now)) || !ask(kCharger, &charger, sizeof(charger))) {
		return false;
	}
	fRate = batterySmooth(fRate, now.rate, (fState & 3) == (now.state & 3));
	fState = now.state;
	const BatteryView view = batteryView(fDetails, now, charger, fRate);
	if (!view.ok) {
		if (fMissed < 3) {
			IOLog("blade-battery: not believed: unit %u, full %u, state %#x, left %u, %u mV\n", fDetails.unit, fDetails.fullCapacity,
			    now.state, now.remaining, now.voltage);
		}
		return false;
	}
	tell(view);
	if (!fShown) {
		fShown = true;
		IOLog("blade-battery: %u%%, %s, %u of %u mAh (new %u), %u mV, %d mA, %u cycles\n", view.percent,
		    view.charging ? "charging" : view.external ? "charger connected" : "on battery", view.remaining, view.capacity, view.design,
		    view.voltage, view.amperage, view.cycles);
		registerService();
	}
	return true;
}

void
BladeBattery::tick(IOTimerEventSource *)
{
	if (look()) {
		fMissed = 0;
	} else if (++fMissed == kGiveUpAfter && fShown) {       // a minute without an answer: no old numbers on the screen
		IOLog("blade-battery: no answers any more\n");
		setBatteryInstalled(false);
		updateStatus();
	}
	fRound++;
	fTimer->setTimeoutMS(kSeconds * 1000);
}

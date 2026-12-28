// SPDX-License-Identifier: GPL-2.0-only
// BladeFan: more air when the processor is hot. The Surface's controller runs the fan itself; macOS can only tell it which of four
// modes to be in, as Linux does on this model (surface_platform_profile.c, MSHW0123). The fan's speed is never set directly.
// Under a closed lid with no screen lit it is told what Linux tells it before a sleep: the display is off (aggregator/controller.c, group 1, commands 0x15 and
// 0x16; an answer of 0 is yes), and the battery mode. When the lid opens, or it gets warm, the display is on again: then keys and trackpad report as before.
// Every five seconds: read the processor's temperature, choose the mode (fan_policy.h), send it when it changes.
//   sudo sysctl debug.blade_fan_quiet=N   0: not quiet under the lid, 1: the battery mode only, 2: the display notice only, 3: both
//   Boot argument blade-fan=0: it stays away.     sudo sysctl debug.blade_fan_held=N   0: by temperature, 1 to 4: this mode always
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <pexpert/pexpert.h>
#include <sys/sysctl.h>
#include "fan_policy.h"
extern "C" int sysctlbyname(const char *name, void *old, size_t *oldSize, void *replace, size_t size);  // the kernel's own (Libkern.exports); the header hides it

// Group, target (1: the controller), instance, command, what to send, its length; then where the answer goes.
class SurfaceSerialHubDriver : public IOService {
public:
	IOReturn sendCommand(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, const UInt8 *send, UInt16 sendLength);
	IOReturn getResponse(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, const UInt8 *send, UInt16 sendLength,
	    UInt8 *answer, UInt16 room, UInt16 *length);
};

enum { kHeat = 0x03, kModeGet = 0x02, kModeSet = 0x03, kFan = 0x05, kFanSpeed = 0x01, kSystem = 0x01, kDisplayOff = 0x15, kDisplayOn = 0x16 };
enum { kQuietMode = 1, kQuietNotice = 2 };
enum { kSeconds = 5, kAgainEvery = 12, kSpeedTries = 3 };

static int fan_held = 0;                        // the owner's choice; 0: by temperature
static int fan_quiet = kQuietMode | kQuietNotice;
static int fan_heat = 0, fan_mode = 0, fan_rpm = -1;
// Not SYSCTL_INT: with the kernel's own headers it marks the setting permanent, and sysctl_register_oid() panics on that.
SYSCTL_DECL(_debug);
#define FAN_OID(name, access, about) \
	static struct sysctl_oid name##_oid = { &sysctl__debug_children, {}, OID_AUTO, \
	    (int)(CTLTYPE_INT | CTLFLAG_OID2 | CTLFLAG_LOCKED | CTLFLAG_KERN | (access)), &name, 0, "blade_" #name, sysctl_handle_int, "I", about, \
	    SYSCTL_OID_VERSION, 0 }
FAN_OID(fan_held, CTLFLAG_RW, "0 by temperature, 1-4 the controller's mode");
FAN_OID(fan_quiet, CTLFLAG_RW, "under a closed lid: 1 battery mode, 2 display notice, 3 both, 0 neither");
FAN_OID(fan_heat, CTLFLAG_RD, "processor, degrees C");
FAN_OID(fan_mode, CTLFLAG_RD, "mode the controller says it is in");
FAN_OID(fan_rpm, CTLFLAG_RD, "turns a minute, -1: it does not say");
static struct sysctl_oid *const fan_oids[] = { &fan_held_oid, &fan_quiet_oid, &fan_heat_oid, &fan_mode_oid, &fan_rpm_oid };

class BladeFan : public IOService {
	OSDeclareDefaultStructors(BladeFan)
	SurfaceSerialHubDriver *fHub = nullptr;
	IOWorkLoop *fLoop = nullptr;
	IOTimerEventSource *fTimer = nullptr;
	FanPolicy fPolicy = { kFanNormal, 0, 0, 0, 0 };
	uint32_t fSent = 0, fRound = 0, fFailed = 0, fSpeedMissed = 0;
	bool fListed = false, fQuiet = false, fToldOff = false, fStill = false;
	bool fWasQuiet = false;
	int fNoNews = -1;
	uint32_t fShut = 0, fTold = 0, fSecond = 0, fAgain = 0;
	bool display(bool on);
	void quiet(uint32_t heat);
	void tick(IOTimerEventSource *);
	bool put(uint32_t mode);
	uint32_t get();
public:
	IOService *probe(IOService *provider, SInt32 *score) override;
	bool start(IOService *provider) override;
	void stop(IOService *provider) override;
	void free() override;
};

OSDefineMetaClassAndStructors(BladeFan, IOService);

static inline uint64_t
readMSR(uint32_t number)
{
	uint32_t low, high;
	__asm__ volatile ("rdmsr" : "=a" (low), "=d" (high) : "c" (number));
	return (uint64_t)high << 32 | low;
}

// Both registers exist only if the processor says it has a package sensor (CPUID 6, bit 6).
static uint32_t
heatNow()
{
	uint32_t a = 6, b = 0, c = 0, d = 0;
	__asm__ volatile ("cpuid" : "+a" (a), "=b" (b), "+c" (c), "=d" (d));
	return a & (1u << 6) ? fanDegrees(readMSR(0x1b1), readMSR(0x1a2)) : 0;
}

IOService *
BladeFan::probe(IOService *provider, SInt32 *score)
{
	int on = 1;
	PE_parse_boot_argn("blade-fan", &on, sizeof(on));
	return on && provider->metaCast("SurfaceSerialHubDriver") ? IOService::probe(provider, score) : nullptr;
}

bool
BladeFan::start(IOService *provider)
{
	if (!IOService::start(provider)) {
		return false;
	}
	fHub = (SurfaceSerialHubDriver *)provider;
	fLoop = IOWorkLoop::workLoop();
	fTimer = IOTimerEventSource::timerEventSource(this, OSMemberFunctionCast(IOTimerEventSource::Action, this, &BladeFan::tick));
	if (fLoop == nullptr || fTimer == nullptr || fLoop->addEventSource(fTimer) != kIOReturnSuccess) {
		IOService::stop(provider);
		return false;
	}
	for (struct sysctl_oid *o : fan_oids) {
		sysctl_register_oid(o);
	}
	fListed = true;
	fTimer->setTimeoutMS(20000);            // after the keyboard and the battery have made their start
	return true;
}

void
BladeFan::stop(IOService *provider)
{
	if (fTimer != nullptr) {
		fTimer->cancelTimeout();
		fTimer->disable();
		fLoop->removeEventSource(fTimer);   // waits for a question that is under way
		if (fToldOff) {
			fToldOff = !display(true);
		}
	}
	if (fListed) {
		for (struct sysctl_oid *o : fan_oids) {
			sysctl_unregister_oid(o);
		}
		fListed = false;
	}
	IOService::stop(provider);
}

void
BladeFan::free()
{
	OSSafeReleaseNULL(fTimer);
	OSSafeReleaseNULL(fLoop);
	IOService::free();
}

bool
BladeFan::put(uint32_t mode)
{
	if (mode < kFanNormal || mode > kFanMost) {
		return false;
	}
	const UInt8 send[4] = { (UInt8)mode, 0, 0, 0 };
	const IOReturn r = fHub->sendCommand(kHeat, 1, 0, kModeSet, send, sizeof(send));
	if (r != kIOReturnSuccess && fFailed < 3) {
		IOLog("blade-fan: mode %u was not taken: %#x\n", mode, r);
	}
	return r == kIOReturnSuccess;
}

uint32_t
BladeFan::get()
{
	UInt8 room[32] = {};
	UInt16 length = 0;
	const IOReturn r = fHub->getResponse(kHeat, 1, 0, kModeGet, nullptr, 0, room, sizeof(room), &length);
	return r == kIOReturnSuccess && length == 8 ? room[0] : 0;
}

bool
BladeFan::display(bool on)
{
	UInt8 room[32] = {};
	UInt16 length = 0;
	const IOReturn r = fHub->getResponse(kSystem, 1, 0, on ? kDisplayOn : kDisplayOff, nullptr, 0, room, sizeof(room), &length);
	const bool good = r == kIOReturnSuccess && length == 1 && room[0] == 0;
	if (fTold++ < 40) {
		IOLog("blade-fan: display %s told, %s (%#x, %u, %u)\n", on ? "on" : "off", good ? "taken" : "NOT taken", r, length, room[0]);
	}
	return good;
}

// Every second: the lid's news must not wait. "On" is sent until it is taken, "off" only once for each closing.
void
BladeFan::quiet(uint32_t heat)
{
	int alone = 0;
	size_t size = sizeof(alone);
	const int error = sysctlbyname("debug.blade_dark_alone", &alone, &size, nullptr, 0);
	const bool shut = error == 0 && alone == 2;

	if (error != fNoNews) {
		fNoNews = error;
		IOLog("blade-fan: the kernel's word about the lid: %s (%d)\n", error ? "NOT readable" : "readable", error);
	}

	fShut = shut ? fShut + 1 : 0;
	if (!shut) {
		fStill = false;
	}
	const bool was = fQuiet;
	fQuiet = fan_quiet != 0 && fanQuiet(fQuiet, shut, heat, fPolicy.smooth);
	if (fToldOff && !(fQuiet && (fan_quiet & kQuietNotice))) {
		fToldOff = !display(true) && ++fAgain < 10;     // ten times is enough for any lost answer
	} else if (fQuiet && !was && (fan_quiet & kQuietNotice)) {
		fAgain = 0;
		fToldOff = true;                        // also if the answer was lost
		(void)display(false);
	}
}

void
BladeFan::tick(IOTimerEventSource *)
{
	quiet(heatNow());
	if (fSecond++ % kSeconds != 0 && fQuiet == fWasQuiet) {
		fTimer->setTimeoutMS(1000);
		return;
	}
	fWasQuiet = fQuiet;
	const uint32_t heat = heatNow(), chosen = fanStep(fPolicy, heat);
	const int held = fan_held;
	const uint32_t want = held >= kFanNormal && held <= kFanMost ? (uint32_t)held : fQuiet && (fan_quiet & kQuietMode) ? (uint32_t)kFanSaver : chosen;
	const bool look = fRound % kAgainEvery == 0;

	fan_heat = (int)heat;
	if (look) {
		fan_mode = (int)get();
		if (fRound == 0) {
			IOLog("blade-fan: started in mode %d, processor %u degrees\n", fan_mode, heat);
		}
		if (fan_mode != 0 && (uint32_t)fan_mode != fSent) {
			fSent = 0;                      // after a sleep the controller may have gone back to its own choice
		}
	}
	if (want != fSent && (fFailed < 3 || look)) {
		if (put(want)) {
			fSent = want;
			fFailed = 0;
			fan_mode = (int)get();
			IOLog("blade-fan: %u degrees, mode %u sent, the controller says %d\n", heat, want, fan_mode);
		} else {
			fFailed++;
		}
	}
	if (fSpeedMissed < kSpeedTries) {               // only a question; not known on this model
		UInt8 room[32] = {};
		UInt16 length = 0;
		if (fHub->getResponse(kFan, 1, 1, kFanSpeed, nullptr, 0, room, sizeof(room), &length) == kIOReturnSuccess && length == 2) {
			fan_rpm = room[0] | room[1] << 8;
			fSpeedMissed = 0;
			if (fan_rpm == 0 && fShut && !fStill) {
				fStill = true;
				IOLog("blade-fan: the fan stands still, %u s after the lid, %u degrees\n", fShut, heat);
			}
		} else if (++fSpeedMissed == kSpeedTries) {
			fan_rpm = -1;
			IOLog("blade-fan: the controller does not tell the fan's speed\n");
		}
	}
	fRound++;
	fTimer->setTimeoutMS(1000);
}

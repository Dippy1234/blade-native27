// SPDX-License-Identifier: GPL-2.0-only
// BladeThunder: the hand switch for the Thunderbolt chip in Tiger Lake laptops (8086:9a1b). It does nothing until an administrator asks
// (tools/thunderbolt.sh): "look" reads the chip's state, "monitors" asks the outside monitors for their names (monitors.inc), "start" lets
// Apple's own driver have the chip, unless the laptop's firmware runs it: then the firmware makes the connections, and two masters would fight. Never at the start of macOS, so a driver
// that stops the machine is gone after a restart. The registers are those of Linux's icl_nhi_ops and nhi_regs.h.
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IOService.h>
#include <IOKit/IOMessage.h>
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/pwr_mgt/RootDomain.h>
#include <os/availability.h>
#undef API_DEPRECATED_WITH_REPLACEMENT          // these marks do not compile here
#define API_DEPRECATED_WITH_REPLACEMENT(...)
#undef API_DEPRECATED
#define API_DEPRECATED(...)
#include <IOKit/pci/IOPCIDevice.h>
#include "thunder_state.h"
#include "monitor_words.h"
#include "outside.h"
#include "supply.h"

extern "C" void blade_say(const char *format, ...);
#include "monitors.inc"
#include "light.inc"
#include "outside.inc"

// A lit monitor's place in macOS's list of services; BladeMetal's BladeOutsideFramebuffer finds it by name.
class BladeOutside : public IOService {
	OSDeclareDefaultStructors(BladeOutside)
public:
	uint32_t number = 0;
	uint64_t window = 0;
	using IOService::callPlatformFunction;
	IOReturn callPlatformFunction(const OSSymbol *name, bool wait, void *p1, void *p2, void *p3, void *p4) override;
};

OSDefineMetaClassAndStructors(BladeOutside, IOService);

IOReturn
BladeOutside::callPlatformFunction(const OSSymbol *name, bool wait, void *p1, void *p2, void *p3, void *p4)
{
	if (name && p1 && name->isEqualTo("BladeOutsideCalls")) {
		*(BladeOutsideCalls *)p1 = {number, outsideScreen, outsideBegin, outsideEnd, outsideUntil, outsideRest, outsideDirect, outsideSettled, outsideHome, outsideListen, window, WINDOW_SIZE};
		return kIOReturnSuccess;
	}
	return IOService::callPlatformFunction(name, wait, p1, p2, p3, p4);
}

class BladeThunder : public IOService {
	OSDeclareDefaultStructors(BladeThunder)
	IOPCIDevice *fChip = nullptr;
	IOLock *fLock = nullptr;
	bool fStarted = false;
	uint32_t fFirmware = ~0u;
	bool fWatched = false;
	BladeOutside *fOutside[LIGHTS] = {};
	bool offer(uint32_t number, uint64_t window);
	bool offerAll();
	static void automatic(void *self, wait_result_t);
	IOReturn look();
	IOReturn begin();
	IOReturn screen();
	static void watch(void *self, wait_result_t);
	static IOReturn power(void *self, void *, UInt32 type, IOService *, void *, vm_size_t);
public:
	bool start(IOService *provider) override;
	void free() override;
	IOReturn setProperties(OSObject *properties) override;
};

OSDefineMetaClassAndStructors(BladeThunder, IOService);

bool
BladeThunder::start(IOService *provider)
{
	fChip = OSDynamicCast(IOPCIDevice, provider);
	fLock = IOLockAlloc();
	if (fChip == nullptr || fLock == nullptr || !IOService::start(provider)) {
		return false;
	}
	registerService();
	char word[8];
	uint32_t wanted = 1, direct = 1;
	PE_parse_boot_argn("blade-outside", &wanted, sizeof(wanted));
	PE_parse_boot_argn("blade-direct", &direct, sizeof(direct));
	outside_direct = direct != 0;
	if (wanted && !PE_parse_boot_argn("-v", word, sizeof(word))) {          // not in Diagnose Mode
		thread_t thread = THREAD_NULL;
		retain();
		if (kernel_thread_start(automatic, this, &thread) == KERN_SUCCESS) {
			thread_deallocate(thread);
		} else {
			release();
		}
	}
	return true;
}

// The outside screens for this start of macOS: offered dark as soon as the built-in one is there, before WindowServer counts them. After a start
// that went wrong macOS draws in software (rootprobe/darwin27/metal_try.inc): then the built-in screen's driver never comes, and this waits for ever.
void
BladeThunder::automatic(void *self, wait_result_t)
{
	BladeThunder *me = (BladeThunder *)self;
	OSDictionary *match = serviceMatching("XnuAppleIntelFramebuffer");
	IOService *panel = match ? waitForMatchingService(match) : nullptr;
	OSSafeReleaseNULL(match);
	if (panel != nullptr) {
		panel->release();
		IOLockLock(me->fLock);
		const bool offered = me->offerAll();
		if (offered) {
			for (OutsideState &each : outside_state) {
				each.wanted = true;     // outsideWatch lights what is plugged in
			}
		}
		IOLockUnlock(me->fLock);
		blade_say("blade-outside: automatic, offered %d\n", offered);
	}
	me->release();
	thread_terminate(current_thread());
}

void
BladeThunder::free()
{
	if (fLock != nullptr) {
		IOLockFree(fLock);
	}
	IOService::free();
}

IOReturn
BladeThunder::look()
{
	const UInt32 id = fChip->extendedConfigRead32(0), power = fChip->extendedConfigRead32(0x84), before = fChip->extendedConfigRead32(THUNDER_FORCE);
	UInt32 ready = fChip->extendedConfigRead32(THUNDER_READY);

	blade_say("blade-thunder: id %#x command %#x power %#x force %#x ready %#x\n", id, fChip->extendedConfigRead32(4), power, before, ready);
	if (id != 0x9a1b8086 || (power & 3) != 0) {
		blade_say("blade-thunder: the chip is asleep, nothing more was read\n");
		return kIOReturnNotReady;
	}
	const bool asked = !(ready & THUNDER_READY_BIT);
	int waited = 0;
	if (asked) {
		fChip->extendedConfigWrite32(THUNDER_FORCE, thunderForce(before));
		for (; waited < 1100 && !(ready & THUNDER_READY_BIT); waited += 5) {
			IOSleep(5);
			ready = fChip->extendedConfigRead32(THUNDER_READY);
		}
	}
	IOReturn result = kIOReturnTimeout;
	IOMemoryMap *map = (ready & THUNDER_READY_BIT) ? fChip->mapDeviceMemoryWithIndex(0, kIOMapInhibitCache) : nullptr;
	if (map != nullptr && map->getLength() >= 0x40000 && (fChip->extendedConfigRead32(4) & 2)) {
		volatile uint32_t *regs = (volatile uint32_t *)map->getVirtualAddress();
		const uint32_t firmware = regs[THUNDER_FIRMWARE / 4], mail = regs[0x3990c / 4], caps = regs[0x39640 / 4];
		blade_say("blade-thunder: firmware %#x mail %#x caps %#x; in charge: %s\n", firmware, mail, caps, thunderOwner(firmware));
		fFirmware = firmware;
		setProperty("Firmware", firmware, 32);
		setProperty("Mail", mail, 32);
		setProperty("Capabilities", caps, 32);
		setProperty("InCharge", thunderOwner(firmware));
		result = kIOReturnSuccess;
	}
	OSSafeReleaseNULL(map);
	setProperty("Ready", ready, 32);
	setProperty("WaitedMS", (UInt32)waited, 32);
	if (asked) {
		fChip->extendedConfigWrite32(THUNDER_FORCE, before);
	}
	blade_say("blade-thunder: look finished, ready %#x after %d ms, result %#x\n", ready, waited, result);
	return result;
}

IOReturn
BladeThunder::begin()
{
	if (fStarted) {
		return kIOReturnBusy;
	}
	const IOReturn seen = look();
	if (seen != kIOReturnSuccess || fFirmware >> 31) {
		blade_say("blade-thunder: not started, the firmware runs the chip or it did not answer\n");
		return seen != kIOReturnSuccess ? seen : kIOReturnExclusiveAccess;
	}
	fStarted = true;
	setProperty("Started", true);
	blade_say("blade-thunder: Apple's driver may have the chip now\n");
	fChip->setProperty("blade-thunder", true);
	fChip->registerService(kIOServiceAsynchronous);
	return kIOReturnSuccess;
}

void
BladeThunder::watch(void *self, wait_result_t)
{
	BladeThunder *me = (BladeThunder *)self;
	for (;;) {
		IOSleep(500);
		IOLockLock(me->fLock);
		for (uint32_t i = 0; i < LIGHTS; i++) {
			outsideWatch(i);
		}
		IOLockUnlock(me->fLock);
	}
}

// The laptop goes off or starts anew: the firmware should find the ports as it left them.
IOReturn
BladeThunder::power(void *self, void *, UInt32 type, IOService *, void *, vm_size_t)
{
	BladeThunder *me = (BladeThunder *)self;
	IOLockLock(me->fLock);
	if (type == kIOMessageSystemWillPowerOff || type == kIOMessageSystemWillRestart) {
		for (uint32_t i = 0; i < LIGHTS; i++) {
			outside_state[i].wanted = false;
			lightOff(light_state[i]);
		}
		outsidePlugsBack();
	} else if (type == kIOMessageSystemWillSleep) {
		for (uint32_t i = 0; i < LIGHTS; i++) {
			outside_state[i].asleep = true;
			outsideClose(i);
			outsideTell(i);
			lightOff(light_state[i]);
		}
	} else if ((type == kIOMessageSystemHasPoweredOn || type == kIOMessageSystemWillNotSleep) && outside_state[0].asleep) {
		outsideWindow();
		for (OutsideState &each : outside_state) {
			each.asleep = false;            // outsideWatch lights the monitors again
		}
	}
	IOLockUnlock(me->fLock);
	return kIOReturnSuccess;
}

// The monitor's place in macOS's list. Below the graphics chip and nowhere else: AppleGPUWrangler, which counts a chip's screens for WindowServer,
// goes up from each new screen by its first parent and gives up at the top. (The built-in screen has the platform first: macOS takes such a one
// only before WindowServer's first start.)
bool
BladeThunder::offer(uint32_t number, uint64_t window)
{
	BladeOutside *made = new BladeOutside;
	if (made == nullptr || !made->init() || !made->attach(outside_chip)) {
		OSSafeReleaseNULL(made);
		return false;
	}
	made->number = number;
	made->window = window + number * WINDOW_SIZE;
	made->setName("blade-outside");
	if (number) {
		made->setLocation("1");
	}
	fOutside[number] = made;
	made->registerService(kIOServiceSynchronous);   // the first screen's driver first: macOS's list has no empty places
	return true;
}

// Both places in macOS's list, lit or not, and the watch over the plugs.
bool
BladeThunder::offerAll()
{
	uint64_t window = 0;
	if (!outsideReady(&window)) {
		return false;
	}
	for (uint32_t i = 0; i < LIGHTS; i++) {
		if (fOutside[i] == nullptr && !offer(i, window)) {
			return false;
		}
	}
	if (!fWatched) {
		thread_t thread = THREAD_NULL;
		fWatched = true;
		retain();                                       // for the thread and the notice, which never end
		registerPrioritySleepWakeInterest(power, this);
		if (kernel_thread_start(watch, this, &thread) == KERN_SUCCESS) {
			thread_deallocate(thread);
		}
	}
	return true;
}

// By hand: lights every monitor there is, the second one only when the first is lit.
IOReturn
BladeThunder::screen()
{
	if (!offerAll()) {
		return kIOReturnUnsupported;
	}
	IOReturn result = kIOReturnBusy;
	for (uint32_t i = 0; i < LIGHTS; i++) {
		if (light_state[i].map != nullptr) {
			continue;
		}
		const IOReturn lit = lightBest(light_state[i], true, true, i != 0);
		if (lit != kIOReturnSuccess) {
			if (i == 0) {
				return lit;
			}
			blade_say("blade-outside: no second monitor (%#x)\n", lit);
			break;
		}
		outside_state[i].failures = 0;
		outside_state[i].wanted = true;
		outside_state[i].asleep = false;
		outsideTell(i);
		blade_say("blade-outside: screen %u for macOS, %ux%u\n", i + 1, outside_state[i].screen.timing.across, outside_state[i].screen.timing.down);
		result = kIOReturnSuccess;
	}
	return result;
}

IOReturn
BladeThunder::setProperties(OSObject *properties)
{
	OSDictionary *asked = OSDynamicCast(OSDictionary, properties);
	const IOReturn allowed = IOUserClient::clientHasPrivilege(current_task(), kIOClientPrivilegeAdministrator);
	if (allowed != kIOReturnSuccess) {
		return allowed;
	}
	if (asked == nullptr) {
		return kIOReturnBadArgument;
	}
	IOReturn result = kIOReturnUnsupported;
	IOLockLock(fLock);
	if (asked->getObject("look") == kOSBooleanTrue) {
		result = fStarted ? kIOReturnBusy : look();     // the chip has one user at a time
	} else if (asked->getObject("monitors") == kOSBooleanTrue) {
		result = light_state[0].map || light_state[1].map ? kIOReturnBusy : monitorsLook(this);
	} else if (asked->getObject("plan") == kOSBooleanTrue) {
		result = lightBest(light_state[0], false, false, false);
	} else if (asked->getObject("light") == kOSBooleanTrue) {
		result = lightBest(light_state[0], true, false, false);
	} else if (asked->getObject("screen") == kOSBooleanTrue) {
		result = screen();
	} else if (asked->getObject("dark") == kOSBooleanTrue) {
		for (uint32_t i = 0; i < LIGHTS; i++) {
			outside_state[i].wanted = false;
			outsideClose(i);
			outsideTell(i);
			lightOff(light_state[i]);
		}
		result = kIOReturnSuccess;
	} else if (asked->getObject("direct") == kOSBooleanTrue || asked->getObject("copy") == kOSBooleanTrue) {      // from the next picture on
		outside_direct = asked->getObject("direct") == kOSBooleanTrue;
		result = kIOReturnSuccess;
	} else if (asked->getObject("start") == kOSBooleanTrue) {
		result = begin();
	}
	IOLockUnlock(fLock);
	return result;
}

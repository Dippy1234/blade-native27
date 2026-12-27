// SPDX-License-Identifier: APSL-2.0
// An outside monitor as a screen for macOS, next to the built-in one (BladePanel.cpp). BladeThunder lights it and offers "blade-outside"
// (thunder/kext/outside.h); WindowServer's pictures go there through the second display pipe (outside_show.inc in BladeMetal.cpp).
// Without a monitor the screen is there too, not connected, with a size that nobody sees. One size, the monitor's own, in four directions: IOGraphics
// keeps the one that System Settings asks for (IOFBTransform); CoreDisplay turns the pictures. It has a controller of its own in IOGraphics: IOFBDependentID is set after that one was made, as BladePanel does,
// so the built-in screen never waits for this one.
#undef _FORTIFY_SOURCE
#define _FORTIFY_SOURCE 0
#include <IOKit/IOLib.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/graphics/IODisplay.h>
#include <IOKit/graphics/IOFramebuffer.h>
#include <kern/clock.h>
#include <libkern/c++/OSNumber.h>
#include "blade_log.h"
#include "outside.h"
#include "turn_refresh.h"


class BladeOutsideFramebuffer : public IOFramebuffer {
	OSDeclareDefaultStructors(BladeOutsideFramebuffer)
	IODisplayModeID fMode = 1;              // 1 to 4, one for each direction
	static uint32_t turnOf(IODisplayModeID mode) { static const uint32_t turns[] = {0, 0x30, 0x60, 0x50}; return known(mode) ? turns[mode - 1] : 0; }
	static bool known(IODisplayModeID mode) { return mode >= 1 && mode <= 4; }
	// CoreDisplay turns the pictures and hands them over in the monitor's own shape, so nothing in our drivers turns. A mode for the monitor on its
	// edge says width and height changed over: IOGraphicsLib does not do that for these numbers (seen on the laptop's own screen, 2026-12-27).
	static bool onEdge(IODisplayModeID mode) { return turnOf(mode) & 0x10; }
	IODisplayModeID wanted()                // what IOGraphics was asked for
	{
		OSObject *said = copyProperty("IOFBTransform");
		OSNumber *number = OSDynamicCast(OSNumber, said);
		const uint32_t turn = number ? number->unsigned32BitValue() & 0xf0 : 0;
		OSSafeReleaseNULL(said);
		for (IODisplayModeID m = 2; m <= 4; m++) if (turnOf(m) == turn) return m;
		return 1;
	}
	BladeOutsideCalls fCalls = {};
	BladeOutsideScreen fScreen = {};        // the last one lit; stays when the monitor goes
	IOService *fAccel = nullptr;
	IOWorkLoop *fLoop = nullptr;
	IOTimerEventSource *fTimer = nullptr;
	IOFBInterruptProc fRefresh = nullptr, fConnect = nullptr;
	OSObject *fRefreshTarget = nullptr, *fConnectTarget = nullptr;
	void *fRefreshRef = nullptr, *fConnectRef = nullptr;
	volatile bool fRefreshOn = false;
	TimingAsker fAsker {};
	IOLock *fConnectLock = nullptr;         // the three fConnect words; held while calling, so that unregistering waits
	bool fConnectOn = true, fConnectMissed = false;
	bool fPower = true;
	uint64_t fPeriod = 10000000;            // ns
	void take();
	void arm();
	static void refreshed(OSObject *owner, IOTimerEventSource *);
	static void changed(void *who);
public:
	bool start(IOService *provider) override;
	void stop(IOService *provider) override;
	void free() override;
	IOReturn enableController() override;
	IODeviceMemory *getApertureRange(IOPixelAperture aperture) override;
	IODeviceMemory *getVRAMRange() override;
	const char *getPixelFormats() override { return IO32BitDirectPixels "\0\0"; }
	IOItemCount getDisplayModeCount() override { return 1; }
	IOReturn getDisplayModes(IODisplayModeID *all) override;
	IOReturn getInformationForDisplayMode(IODisplayModeID mode, IODisplayModeInformation *info) override;
	UInt64 getPixelFormatsForDisplayMode(IODisplayModeID, IOIndex) override { return 0; }
	IOReturn getPixelInformation(IODisplayModeID mode, IOIndex depth, IOPixelAperture aperture, IOPixelInformation *info) override;
	IOReturn getCurrentDisplayMode(IODisplayModeID *mode, IOIndex *depth) override;
	IOReturn getStartupDisplayMode(IODisplayModeID *mode, IOIndex *depth) override { return getCurrentDisplayMode(mode, depth); }
	IOReturn setDisplayMode(IODisplayModeID mode, IOIndex depth) override;
	IOReturn setStartupDisplayMode(IODisplayModeID mode, IOIndex depth) override { return known(mode) && !depth ? kIOReturnSuccess : kIOReturnBadArgument; }
	IOReturn getTimingInfoForDisplayMode(IODisplayModeID mode, IOTimingInformation *info) override;
	// Sizes that macOS makes itself from the monitor's description would get numbers of their own: only the lit one can be shown.
	IOReturn validateDetailedTiming(void *, IOByteCount) override { return kIOReturnUnsupportedMode; }
	IOReturn setDetailedTimings(OSArray *) override { return kIOReturnUnsupported; }
	IOItemCount getConnectionCount() override { return 1; }
	IOReturn getAttribute(IOSelect attribute, uintptr_t *value) override;
	IOReturn setAttribute(IOSelect attribute, uintptr_t value) override;
	IOReturn getAttributeForConnection(IOIndex index, IOSelect attribute, uintptr_t *value) override;
	IOReturn setAttributeForConnection(IOIndex index, IOSelect attribute, uintptr_t value) override;
	IOReturn connectFlags(IOIndex index, IODisplayModeID mode, IOOptionBits *flags) override;
	using IOFramebuffer::setProperty;
	bool setProperty(const char *key, unsigned long long value, unsigned int bits) override
	{
		return IOFramebuffer::setProperty(key, key && !strcmp(key, kIOFBMemorySizeKey) ? 1536ULL << 20 : value, bits);
	}
	bool hasDDCConnect(IOIndex index) override { return index == 0 && fCalls.screen(fCalls.number, nullptr); }
	IOReturn getDDCBlock(IOIndex index, UInt32 number, IOSelect type, IOOptionBits options, UInt8 *data, IOByteCount *length) override;
	IOReturn setGammaTable(UInt32, UInt32, UInt32, void *) override { return kIOReturnSuccess; }
	IOReturn setGammaTable(UInt32, UInt32, UInt32, void *, bool) override { return kIOReturnSuccess; }
	bool isConsoleDevice() override { return false; }
	using IOFramebuffer::callPlatformFunction;
	IOReturn callPlatformFunction(const OSSymbol *name, bool wait, void *p1, void *p2, void *p3, void *p4) override;
	void getVBLTime(AbsoluteTime *time, AbsoluteTime *delta) override;
	IOReturn registerForInterruptType(IOSelect type, IOFBInterruptProc proc, OSObject *target, void *ref, void **made) override;
	IOReturn unregisterInterrupt(void *made) override;
	IOReturn setInterruptState(void *made, UInt32 state) override;
};

OSDefineMetaClassAndStructors(BladeOutsideFramebuffer, IOFramebuffer)

// The monitor that is lit now, if one is.
void BladeOutsideFramebuffer::take()
{
	BladeOutsideScreen now = {};
	if (!fCalls.screen(fCalls.number, &now)) return;
	fScreen = now;
	const LightTiming &t = fScreen.timing;
	fPeriod = (uint64_t)t.across_all * t.down_all * 1000000 / t.khz;
}

bool BladeOutsideFramebuffer::start(IOService *provider)
{
	const OSSymbol *ask = OSSymbol::withCString("BladeOutsideCalls");
	const IOReturn got = provider && ask ? provider->callPlatformFunction(ask, false, &fCalls, nullptr, nullptr, nullptr) : kIOReturnNoMemory;
	OSSafeReleaseNULL(ask);
	if (got != kIOReturnSuccess || !fCalls.screen) return false;
	take();
	if (!fScreen.timing.khz) {              // no monitor yet; never without a size: IOGraphics counts with it
		fScreen.timing = {148500, 1920, 2200, 2008, 2052, 1080, 1125, 1084, 1089, true, true};
		fScreen.row = 1920 * 4;
		fPeriod = 16666667;
	}
	fConnectLock = IOLockAlloc();
	if (!fConnectLock) return false;
	// before macOS can see this screen: its display pipe may be opened first
	OSDictionary *match = IOService::serviceMatching("BladeMetalAccelerator");
	IOService *accel = match ? IOService::waitForMatchingService(match, 5ULL * kSecondScale) : nullptr;
	OSSafeReleaseNULL(match);
	const OSSymbol *give = OSSymbol::withCString("BladeOutsideCalls");
	const bool taken = accel && give && accel->callPlatformFunction(give, false, &fCalls, this, nullptr, nullptr) == kIOReturnSuccess;
	OSSafeReleaseNULL(give);
	if (!taken) {
		IOLog("blade-outside: the graphics driver does not take a second screen\n");
		OSSafeReleaseNULL(accel);
		return false;
	}
	fAccel = accel;
	setProperty("BladeOutsideNumber", fCalls.number, 32);   // before macOS sees it: the graphics driver looks for it
	const bool good = IOFramebuffer::start(provider);
	IOLog("blade-outside: screen %u, %ux%u, for macOS: %s\n", fCalls.number + 1, fScreen.timing.across, fScreen.timing.down, good ? "offered" : "REFUSED");
	return good;
}

IOReturn BladeOutsideFramebuffer::enableController()
{
	setProperty(kIOFBDependentIDKey, fAccel->getRegistryEntryID(), 64);
	setProperty(kIOFBDependentIndexKey, fCalls.number + 1ULL, 32);
	setProperty("IOAccelRevision", 2ULL, 32);
	setProperty(kIOFBGammaCountKey, 16ULL, 32);     // as BladePanel: every step costs WindowServer time
	setProperty("IOFBProbeOptions", (uint64_t)0x400, 32);  // kIOFBSetTransform: System Settings offers Rotation
	fLoop = IOWorkLoop::workLoop();
	fTimer = fLoop ? IOTimerEventSource::timerEventSource(this, refreshed) : nullptr;
	if (!fTimer || fLoop->addEventSource(fTimer) != kIOReturnSuccess) return kIOReturnNoMemory;
	fCalls.listen(fCalls.number, changed, this);
	take();                                 // it can have been lit since start()
	IOLog("blade-outside: screen %u opened by WindowServer\n", fCalls.number + 1);
	return kIOReturnSuccess;
}

void BladeOutsideFramebuffer::stop(IOService *provider)
{
	fRefreshOn = false;
	if (fCalls.listen) fCalls.listen(fCalls.number, nullptr, nullptr);
	if (fTimer) {
		fTimer->cancelTimeout();
		fLoop->removeEventSource(fTimer);
	}
	IOFramebuffer::stop(provider);
}

void BladeOutsideFramebuffer::free()
{
	OSSafeReleaseNULL(fTimer);
	OSSafeReleaseNULL(fLoop);
	OSSafeReleaseNULL(fAccel);
	if (fConnectLock) IOLockFree(fConnectLock);
	IOFramebuffer::free();
}

// From BladeThunder's thread: a monitor came or went.
void BladeOutsideFramebuffer::changed(void *who)
{
	BladeOutsideFramebuffer *me = (BladeOutsideFramebuffer *)who;
	const bool lit = me->fCalls.screen(me->fCalls.number, nullptr);
	IOLog("blade-outside: monitor %u %s\n", me->fCalls.number + 1, lit ? "is there" : "went");
	IOLockLock(me->fConnectLock);
	if (me->fConnect && me->fConnectOn) me->fConnect(me->fConnectTarget, me->fConnectRef);
	else me->fConnectMissed = true;
	IOLockUnlock(me->fConnectLock);
}

IODeviceMemory *BladeOutsideFramebuffer::getApertureRange(IOPixelAperture aperture)
{
	return aperture == kIOFBSystemAperture ? getVRAMRange() : nullptr;     // all of it: never too short for IOGraphics
}

IODeviceMemory *BladeOutsideFramebuffer::getVRAMRange()
{
	return IODeviceMemory::withRange(fCalls.window, fCalls.window_size);
}

IOReturn BladeOutsideFramebuffer::getDisplayModes(IODisplayModeID *all)
{
	if (!all) return kIOReturnBadArgument;
	*all = wanted();
	return kIOReturnSuccess;
}

extern volatile uint32_t bladeCopyTurned[2];
volatile uint32_t bladeCopyTurned[2];       // outside_show.inc copies a turned screen's pictures

IOReturn BladeOutsideFramebuffer::setDisplayMode(IODisplayModeID mode, IOIndex depth)
{
	if (!known(mode) || depth) return kIOReturnBadArgument;
	if (mode != fMode) IOLog("blade-outside: screen %u turned by %u\n", fCalls.number + 1, (unsigned)(mode - 1) * 90);
	fMode = mode;
	bladeCopyTurned[fCalls.number & 1] = turnOf(mode) != 0;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::getInformationForDisplayMode(IODisplayModeID mode, IODisplayModeInformation *info)
{
	if (!known(mode) || !info) return kIOReturnBadArgument;
	bzero(info, sizeof(*info));
	fAsker.information();
	info->nominalWidth = onEdge(mode) ? fScreen.timing.down : fScreen.timing.across;
	info->nominalHeight = onEdge(mode) ? fScreen.timing.across : fScreen.timing.down;
	info->refreshRate = (IOFixed1616)(((1000000000ULL << 16) + fPeriod / 2) / fPeriod);
	info->maxDepthIndex = 0;
	IOOptionBits flags = 0;
	connectFlags(0, mode, &flags);
	info->flags = flags | kDisplayModeAlwaysShowFlag | (onEdge(mode) ? kDisplayModeValidForHiResFlag : 0);     // an offer, not the first choice
	info->imageWidth = onEdge(mode) ? fScreen.high_mm : fScreen.wide_mm;
	info->imageHeight = onEdge(mode) ? fScreen.wide_mm : fScreen.high_mm;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::getPixelInformation(IODisplayModeID mode, IOIndex depth, IOPixelAperture aperture, IOPixelInformation *info)
{
	if (!known(mode) || depth || aperture != kIOFBSystemAperture || !info) return kIOReturnBadArgument;
	bzero(info, sizeof(*info));
	fAsker.pixels(mode);
	info->bytesPerRow = onEdge(mode) ? fScreen.timing.down * 4 : fScreen.row;
	info->bitsPerPixel = 32;
	info->pixelType = kIORGBDirectPixels;
	info->componentCount = 3;
	info->bitsPerComponent = 8;
	info->componentMasks[0] = 0x00ff0000;
	info->componentMasks[1] = 0x0000ff00;
	info->componentMasks[2] = 0x000000ff;
	strlcpy(info->pixelFormat, IO32BitDirectPixels, sizeof(info->pixelFormat));
	info->activeWidth = onEdge(mode) ? fScreen.timing.down : fScreen.timing.across;
	info->activeHeight = onEdge(mode) ? fScreen.timing.across : fScreen.timing.down;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::getCurrentDisplayMode(IODisplayModeID *mode, IOIndex *depth)
{
	if (mode) *mode = fMode;
	if (depth) *depth = 0;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::getTimingInfoForDisplayMode(IODisplayModeID mode, IOTimingInformation *info)
{
	if (!known(mode) || !info) return kIOReturnBadArgument;
	const LightTiming &s = fScreen.timing;
	bzero(info, sizeof(*info));
	// Turned, it says no timing: IOGraphicsLib would take the size for one to be scaled and turned by itself, and strike it off the list.
	info->flags = turnOf(mode) && !fAsker.setup(mode) ? 0 : kIODetailedTimingValid;
	IODetailedTimingInformationV2 &t = info->detailedInfo.v2;
	t.signalConfig = kIODigitalSignal;
	t.pixelClock = t.minPixelClock = t.maxPixelClock = (UInt64)s.khz * 1000;
	t.horizontalActive = s.across;
	t.horizontalBlanking = s.across_all - s.across;
	t.horizontalSyncOffset = s.sync_at - s.across;
	t.horizontalSyncPulseWidth = s.sync_end - s.sync_at;
	t.verticalActive = s.down;
	t.verticalBlanking = s.down_all - s.down;
	t.verticalSyncOffset = s.down_sync_at - s.down;
	t.verticalSyncPulseWidth = s.down_sync_end - s.down_sync_at;
	t.horizontalSyncConfig = s.sync_up ? kIOSyncPositivePolarity : 0;
	t.verticalSyncConfig = s.down_sync_up ? kIOSyncPositivePolarity : 0;
	t.numLinks = 1;
	t.pixelEncoding = kIOPixelEncodingRGB444;
	t.bitsPerColorComponent = kIOBitsPerColorComponent8;
	t.colorimetry = kIOColorimetrysRGB;
	t.dynamicRange = kIODynamicRangeSDR;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::getAttribute(IOSelect attribute, uintptr_t *value)
{
	if (!value) return kIOReturnBadArgument;
	switch (attribute) {
	case kIOHardwareCursorAttribute:        // WindowServer draws the pointer into its pictures
	case kIOClamshellStateAttribute:
	case kIOFBVariableRefreshRate:
		*value = 0;
		return kIOReturnSuccess;
	case kIOPowerAttribute:
	case kIODriverPowerAttribute:
		*value = fPower;
		return kIOReturnSuccess;
	default:
		return IOFramebuffer::getAttribute(attribute, value);
	}
}

IOReturn BladeOutsideFramebuffer::setAttribute(IOSelect attribute, uintptr_t value)
{
	switch (attribute) {
	case kIOPowerAttribute:
	case kIODriverPowerAttribute:
		if (fPower != (value != 0)) IOLog("blade-outside: screen %u power %lu\n", fCalls.number + 1, (unsigned long)value);
		fPower = value != 0;
		fCalls.rest(fCalls.number, !fPower);
		return kIOReturnSuccess;
	case kIOWindowServerActiveAttribute:
	case 0x77736161u:                       // 'wsaa'
		return kIOReturnSuccess;
	default:
		return IOFramebuffer::setAttribute(attribute, value);
	}
}

// `value` can be null: IODisplay asks so whether an attribute is known at all.
IOReturn BladeOutsideFramebuffer::getAttributeForConnection(IOIndex index, IOSelect attribute, uintptr_t *value)
{
	uintptr_t answer = 0;
	if (index) return kIOReturnBadArgument;
	switch (attribute) {
	case kConnectionChanged:
		take();
		break;
	case kConnectionFlags:
	case kConnectionSupportsHLDDCSense:
		break;
	case kConnectionEnable:
	case kConnectionCheckEnable:
		answer = fCalls.screen(fCalls.number, nullptr);
		break;
	case kConnectionColorDepthsSupported:
	case kConnectionControllerDepthsSupported:
	case kConnectionControllerColorDepth:
		answer = kIODisplayRGBColorComponentBits8;
		break;
	case kConnectionSupportsAppleSense:
	case kConnectionSupportsLLDDCSense:
		return kIOReturnUnsupported;
	default:
		return IOFramebuffer::getAttributeForConnection(index, attribute, value);
	}
	if (value) *value = answer;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::setAttributeForConnection(IOIndex index, IOSelect attribute, uintptr_t value)
{
	if (index) return kIOReturnBadArgument;
	switch (attribute) {
	case kConnectionPower:
	case kConnectionEnable:
	case kConnectionSyncEnable:
		return kIOReturnSuccess;
	default:
		return IOFramebuffer::setAttributeForConnection(index, attribute, value);
	}
}

IOReturn BladeOutsideFramebuffer::connectFlags(IOIndex index, IODisplayModeID mode, IOOptionBits *flags)
{
	if (index || !known(mode) || !flags) return kIOReturnBadArgument;
	*flags = kDisplayModeValidFlag | kDisplayModeSafeFlag | kDisplayModeDefaultFlag | kDisplayModeNativeFlag | kDisplayModeAcceleratorBackedFlag;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::getDDCBlock(IOIndex index, UInt32 number, IOSelect type, IOOptionBits, UInt8 *data, IOByteCount *length)
{
	if (!fCalls.screen(fCalls.number, nullptr)) return kIOReturnNotAttached;
	if (index || number != 1 || type != kIODDCBlockTypeEDID || !data || (length && *length < 128)) return kIOReturnUnsupported;
	memcpy(data, fScreen.edid, 128);
	if (length) *length = 128;
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::callPlatformFunction(const OSSymbol *name, bool wait, void *p1, void *p2, void *p3, void *p4)
{
	if (name && name->isEqualTo("XnuDisplayTiming")) {
		IOTimingInformation info;
		if (!p1) return kIOReturnBadArgument;
		getTimingInfoForDisplayMode(1, &info);
		*(IODetailedTimingInformationV2 *)p1 = info.detailedInfo.v2;
		return kIOReturnSuccess;
	}
	return IOFramebuffer::callPlatformFunction(name, wait, p1, p2, p3, p4);
}

void BladeOutsideFramebuffer::getVBLTime(AbsoluteTime *time, AbsoluteTime *delta)
{
	uint64_t now = 0;
	absolutetime_to_nanoseconds(mach_absolute_time(), &now);
	const uint64_t left = fCalls.until(fCalls.number, fPeriod, true), since = left && left <= fPeriod ? fPeriod - left : now % fPeriod;
	if (time) nanoseconds_to_absolutetime(now > since ? now - since : now, time);
	if (delta) nanoseconds_to_absolutetime(fPeriod, delta);
}

void BladeOutsideFramebuffer::arm()
{
	uint64_t now = 0, left = fCalls.until(fCalls.number, fPeriod, false);
	if (!left) {
		absolutetime_to_nanoseconds(mach_absolute_time(), &now);
		left = fPeriod - now % fPeriod;
		if (left < 500000) left += fPeriod;
	}
	if (fTimer && fRefreshOn) fTimer->setTimeout((UInt32)left, kNanosecondScale);
}

void BladeOutsideFramebuffer::refreshed(OSObject *owner, IOTimerEventSource *)
{
	BladeOutsideFramebuffer *me = OSDynamicCast(BladeOutsideFramebuffer, owner);
	if (!me || !me->fRefreshOn) return;
	if (me->fRefresh) me->fRefresh(me->fRefreshTarget, me->fRefreshRef);
	if (turnOf(me->fMode)) {
		uint64_t delta = 0;
		nanoseconds_to_absolutetime(me->fPeriod, &delta);
		bladeTellRefresh(me->priv, delta);
	}
	me->arm();
}

IOReturn BladeOutsideFramebuffer::registerForInterruptType(IOSelect type, IOFBInterruptProc proc, OSObject *target, void *ref, void **made)
{
	if (type == kIOFBVBLInterruptType) {
		fRefreshTarget = target;
		fRefreshRef = ref;
		fRefresh = proc;
		if (made) *made = (void *)1;
		return kIOReturnSuccess;
	}
	if (type == kIOFBConnectInterruptType) {
		IOLockLock(fConnectLock);
		fConnectTarget = target;
		fConnectRef = ref;
		fConnect = proc;
		IOLockUnlock(fConnectLock);
		if (made) *made = (void *)2;
		return kIOReturnSuccess;
	}
	return kIOReturnUnsupported;
}

IOReturn BladeOutsideFramebuffer::unregisterInterrupt(void *made)
{
	if (made == (void *)1) {
		fRefreshOn = false;
		if (fTimer) fTimer->cancelTimeout();
		fRefresh = nullptr;
	} else if (made == (void *)2) {
		IOLockLock(fConnectLock);
		fConnect = nullptr;
		IOLockUnlock(fConnectLock);
	} else {
		return kIOReturnBadArgument;
	}
	return kIOReturnSuccess;
}

IOReturn BladeOutsideFramebuffer::setInterruptState(void *made, UInt32 state)
{
	if (made == (void *)2) {
		IOLockLock(fConnectLock);
		fConnectOn = state != 0;
		if (fConnectOn && fConnectMissed && fConnect) {
			fConnectMissed = false;
			fConnect(fConnectTarget, fConnectRef);
		}
		IOLockUnlock(fConnectLock);
		return kIOReturnSuccess;
	}
	if (made != (void *)1) return kIOReturnBadArgument;
	fRefreshOn = state != 0;
	if (fRefreshOn) arm();
	else if (fTimer) fTimer->cancelTimeout();
	return kIOReturnSuccess;
}

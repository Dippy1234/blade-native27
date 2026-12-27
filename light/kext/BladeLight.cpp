// SPDX-License-Identifier: GPL-2.0-only
// BladeLight: the Surface Laptop Studio's ambient light sensor. The Surface's controller offers its sensors as a HID device
// (group 0x15, instance 6 in Linux's surface_aggregator_registry). This reads the description, switches the light sensor on as
// Linux's hid-sensor driver does, and shows the reading as the property BladeLux (thousandths of a lux).
// BladeLightEvents hands the reading, in whole lux, to macOS as the light sensor of the built-in screen: what automatic brightness
// (CoreBrightness) looks for. Boot argument blade-light=0: all of it stays away; blade-autobright=0: only BladeLightEvents.
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/hidevent/IOHIDEventService.h>
#include <pexpert/pexpert.h>
#include "light_sensor.h"
#include "turn.h"

// BigSurface's own classes, as far as they are used here.
class SurfaceSerialHubClient : public IOService {
	OSDeclareAbstractStructors(SurfaceSerialHubClient)
public:
	virtual void eventReceived(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, UInt8 *data, UInt16 length) = 0;
};
enum SurfaceSerialEventRegistryType : int { kRegistry = 1 };    // the one the keyboard uses
class SurfaceSerialHubDriver : public IOService {
public:
	IOReturn getResponse(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, const UInt8 *send, UInt16 sendLength,
	    UInt8 *answer, UInt16 room, UInt16 *length);
	IOReturn sendCommand(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, const UInt8 *send, UInt16 sendLength);
	IOReturn registerEvent(SurfaceSerialHubClient *client, SurfaceSerialEventRegistryType type, UInt8 group, UInt8 instance);
	IOReturn unregisterEvent(SurfaceSerialHubClient *client, SurfaceSerialEventRegistryType type, UInt8 group, UInt8 instance);
};

enum { kGroup = 0x15, kGetFeature = 2, kSetFeature = 3, kDescribe = 4, kPart = 0x76, kRoom = 4096, kTickMS = 200 };

// CoreBrightness takes an event service of usage page 0xFF00, usage 4, for the built-in screen's light sensor.
class BladeLightEvents : public IOHIDEventService {
	OSDeclareDefaultStructors(BladeLightEvents)
	enum { kPage = 0xff00, kUsage = 4, kAmbientLight = 12, kEveryMicroseconds = 200000 };
	IOWorkLoop *fLoop = nullptr;
	volatile UInt32 fLux = 0;
	static IOHIDEvent *event(UInt32 lux);
protected:
	bool handleStart(IOService *) override { return true; }
	OSString *getTransport() override { return OSString::withCString("SPI"); }
	OSString *getManufacturer() override { return OSString::withCString("Blade"); }
	OSString *getProduct() override { return OSString::withCString("Surface Light Sensor"); }
	OSArray *getDeviceUsagePairs() override;
	UInt32 getReportInterval() override { return kEveryMicroseconds; }
	UInt32 getPrimaryUsagePage() override { return kPage; }
	UInt32 getPrimaryUsage() override { return kUsage; }
public:
	static BladeLightEvents *make(IOService *provider);
	IOWorkLoop *getWorkLoop() const override { return fLoop; }
	IOHIDEvent *copyEvent(IOHIDEventType type, IOHIDEvent *matching, IOOptionBits options) override;
	void free() override;
	void tell(UInt32 lux);
};

class BladeLight : public SurfaceSerialHubClient {
	OSDeclareDefaultStructors(BladeLight)
	SurfaceSerialHubDriver *fHub = nullptr;
	IOWorkLoop *fLoop = nullptr;
	IOTimerEventSource *fTimer = nullptr;
	LightSensor fSensor = {};
	UInt8 fInstance = 0;
	bool fListening = false;
	volatile UInt64 fMilli = 0;     // written by the controller's thread, read by ours
	volatile UInt32 fReports = 0, fOthers = 0;
	UInt64 fHighest = 0;
	UInt8 fRaw[24] = {};            // the last report as it came, for looking at; a torn copy does no harm
	volatile UInt32 fRawLength = 0;
	UInt32 fShown = 0, fRound = 0;
	BladeLightEvents *fEvents = nullptr;
	LightNews fNews = {};
	UInt32 fTold = 0;
	bool fOffered = false;          // tried once
	// motion.inc
	LightSensor fMotion = {};
	UInt8 fMotionFound[64] = {};
	bool fMotionKept = false, fMotionOn = false, fTurning = false, fShapeKnown = false, fShapeTold = false, fUprightDue = false;
	volatile bool fAuto = true, fWatch = false;
	volatile UInt64 fMoved = 0;     // x, y, z in 16 bits each; written by the controller's thread
	volatile UInt32 fMotionReports = 0, fByHand = kUnknownShape, fMap = 0;
	UInt32 fMotionSeen = 0, fMotionFailed = 0, fShape = kUnknownShape, fShapeSource = 0, fShapeFailed = 0, fSinceShape = 1000, fRest = 0, fTurns = 0;
	TurnRule fRule = { kNoTurn, 0 };
	IOService *fScreen = nullptr, *fWrangler = nullptr;
	UInt32 shape();
	bool motion(bool on);
	bool lit();
	bool turn(UInt8 way, const char *why);
	void turning();
	bool describe(UInt8 instance, UInt8 entry, UInt8 *into, UInt32 room, UInt32 *length);
	bool find(UInt8 instance);
	bool wake(bool hurry);
	void tick(IOTimerEventSource *);
	void say(const char *state);
public:
	IOService *probe(IOService *provider, SInt32 *score) override;
	bool start(IOService *provider) override;
	void stop(IOService *provider) override;
	void free() override;
	IOReturn setProperties(OSObject *properties) override;
	void eventReceived(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, UInt8 *data, UInt16 length) override;
};

OSDefineMetaClassAndStructors(BladeLight, SurfaceSerialHubClient);
OSDefineMetaClassAndStructors(BladeLightEvents, IOHIDEventService);

#include "motion.inc"

IOHIDEvent *
BladeLightEvents::event(UInt32 lux)
{
	return IOHIDEvent::ambientLightSensorEvent(mach_absolute_time(), lux, 0, 0, 0, 0, 0);
}

// The answer to "how light is it now?", before the first reading that changes.
IOHIDEvent *
BladeLightEvents::copyEvent(IOHIDEventType type, IOHIDEvent *matching, IOOptionBits options)
{
	return type == kAmbientLight ? event(fLux) : IOHIDEventService::copyEvent(type, matching, options);
}

OSArray *
BladeLightEvents::getDeviceUsagePairs()
{
	OSArray *pairs = OSArray::withCapacity(1);
	OSDictionary *pair = OSDictionary::withCapacity(2);
	OSNumber *page = OSNumber::withNumber(kPage, 32), *usage = OSNumber::withNumber(kUsage, 32);
	if (pairs != nullptr && pair != nullptr && page != nullptr && usage != nullptr) {
		pair->setObject(kIOHIDDeviceUsagePageKey, page);
		pair->setObject(kIOHIDDeviceUsageKey, usage);
		pairs->setObject(pair);
	}
	OSSafeReleaseNULL(usage);
	OSSafeReleaseNULL(page);
	OSSafeReleaseNULL(pair);
	return pairs;
}

// Started, or null.
BladeLightEvents *
BladeLightEvents::make(IOService *provider)
{
	BladeLightEvents *me = new BladeLightEvents;
	OSDictionary *about = OSDictionary::withCapacity(4), *plugins = OSDictionary::withCapacity(2);
	OSString *library = OSString::withCString("IOHIDFamily.kext/Contents/PlugIns/IOHIDLib.plugin");
	bool good = me != nullptr && about != nullptr && plugins != nullptr && library != nullptr;
	if (good) {
		// What Apple's own event drivers carry in their Info.plist, so that programs find them.
		plugins->setObject("7DDEECA8-A7B4-11DA-8A0E-0014519758EF", library);
		plugins->setObject("FA12FA38-6F1A-11D4-BA0C-0005028F18D5", library);
		about->setObject("IOCFPlugInTypes", plugins);
		about->setObject("HIDServiceSupport", kOSBooleanTrue);
		about->setObject("Built-In", kOSBooleanTrue);
		good = me->init(about) && (me->fLoop = IOWorkLoop::workLoop()) != nullptr && me->attach(provider);
		if (good && !me->start(provider)) {
			me->detach(provider);
			good = false;
		}
	}
	OSSafeReleaseNULL(library);
	OSSafeReleaseNULL(plugins);
	OSSafeReleaseNULL(about);
	if (!good) {
		OSSafeReleaseNULL(me);
	}
	return me;
}

void
BladeLightEvents::free()
{
	OSSafeReleaseNULL(fLoop);
	IOHIDEventService::free();
}

void
BladeLightEvents::tell(UInt32 lux)
{
	fLux = lux;
	if (IOHIDEvent *now = event(lux)) {
		dispatchEvent(now);
		now->release();
	}
}

void
BladeLight::say(const char *state)
{
	setProperty("BladeLightState", state);
	IOLog("blade-light: %s\n", state);
}

IOService *
BladeLight::probe(IOService *provider, SInt32 *score)
{
	int on = 1;
	PE_parse_boot_argn("blade-light", &on, sizeof(on));
	return on && provider->metaCast("SurfaceSerialHubDriver") ? IOService::probe(provider, score) : nullptr;
}

bool
BladeLight::start(IOService *provider)
{
	if (!IOService::start(provider)) {
		return false;
	}
	fHub = (SurfaceSerialHubDriver *)provider;
	fLoop = IOWorkLoop::workLoop();
	fTimer = IOTimerEventSource::timerEventSource(this, OSMemberFunctionCast(IOTimerEventSource::Action, this, &BladeLight::tick));
	if (fLoop == nullptr || fTimer == nullptr || fLoop->addEventSource(fTimer) != kIOReturnSuccess) {
		IOService::stop(provider);
		return false;
	}
	setProperty("BladeTurnAuto", fAuto);
	say("waiting");
	registerService();                      // so that programs find it (motion.inc)
	fTimer->setTimeoutMS(6000);             // after the keyboard, the touchpad and the battery
	return true;
}

void
BladeLight::stop(IOService *provider)
{
	if (fTimer != nullptr) {
		fTimer->cancelTimeout();
		fTimer->disable();
		fLoop->removeEventSource(fTimer);
	}
	if (fEvents != nullptr) {
		fEvents->terminate();
	}
	if (fListening) {
		fHub->unregisterEvent(this, kRegistry, kGroup, fInstance);
		fListening = false;
	}
	IOService::stop(provider);
}

void
BladeLight::free()
{
	OSSafeReleaseNULL(fScreen);
	OSSafeReleaseNULL(fWrangler);
	OSSafeReleaseNULL(fEvents);
	OSSafeReleaseNULL(fTimer);
	OSSafeReleaseNULL(fLoop);
	IOService::free();
}

// The controller hands a description over in parts: entry (1), offset (4), length (4), end (1), then the bytes.
bool
BladeLight::describe(UInt8 instance, UInt8 entry, UInt8 *into, UInt32 room, UInt32 *length)
{
	UInt32 have = 0;
	while (have < room) {
		UInt8 ask[10] = { entry }, answer[128] = {};
		UInt16 got = 0;
		UInt32 part = kPart, offset = 0;
		memcpy(ask + 1, &have, 4);
		memcpy(ask + 5, &part, 4);
		if (fHub->getResponse(kGroup, 1, instance, kDescribe, ask, sizeof(ask), answer, sizeof(answer), &got) != kIOReturnSuccess ||
		    got < sizeof(ask)) {
			return false;
		}
		memcpy(&offset, answer + 1, 4);
		memcpy(&part, answer + 5, 4);
		if (offset != have || part == 0 || part > got - sizeof(ask) || part > room - have) {
			return false;
		}
		memcpy(into + have, answer + sizeof(ask), part);
		have += part;
		if (answer[9]) {
			break;
		}
	}
	*length = have;
	return true;
}

bool
BladeLight::find(UInt8 instance)
{
	UInt8 head[9] = {};
	UInt32 length = 0;
	if (!describe(instance, 0, head, sizeof(head), &length) || length != sizeof(head)) {
		return false;
	}
	const UInt32 size = head[7] | head[8] << 8;             // the HID descriptor: how long the report descriptor is
	if (size == 0 || size > kRoom) {
		return false;
	}
	UInt8 *all = (UInt8 *)IOMallocData(size);
	bool good = false;
	if (all != nullptr) {
		if (describe(instance, 1, all, size, &length) && length == size) {
			char key[40];
			snprintf(key, sizeof(key), "BladeLightDescriptor%u", instance);
			setProperty(key, all, size);
			good = light_parse(all, size, &fSensor);
			int on = 1;
			char word[8];
			PE_parse_boot_argn("blade-turn", &on, sizeof(on));
			fTurning = good && motion_parse(all, size, &fMotion) && on && !PE_parse_boot_argn("-v", word, sizeof(word));
			setProperty("BladeMotionState", fTurning ? "off" : on ? "no sensor, or Diagnose Mode" : "switched off");
		}
		IOFreeData(all, size);
	}
	return good;
}

bool
BladeLight::wake(bool hurry)
{
	const LightField *on = &fSensor.reporting;
	UInt8 report[256] = {};
	UInt16 got = 0;
	if (!on->found) {
		return true;                                    // nothing to switch on
	}
	const UInt8 number = on->report;
	if (fSensor.featureBytes == 0 || fSensor.featureBytes > sizeof(report) ||
	    fHub->getResponse(kGroup, 1, fInstance, kGetFeature, &number, 1, report, sizeof(report), &got) != kIOReturnSuccess) {
		return false;
	}
	setProperty("BladeLightFeature", report, got);
	if (got < fSensor.featureBytes || got > sizeof(report) || report[0] != number) {
		return false;
	}
	light_write(report, on);
	if (fSensor.power.found && fSensor.power.report == number) {
		light_write(report, &fSensor.power);
	}
	// Five readings a second are plenty; left alone, this controller sent 200. Should it then say nothing: the shortest it allows.
	if (!hurry && fSensor.interval.found && fSensor.interval.report == number) {
		LightField every = fSensor.interval;
		every.value = 200;
		light_write(report, &every);
	}
	if (hurry && fSensor.interval.found && fSensor.least.found && fSensor.interval.report == number && fSensor.least.report == number) {
		LightField every = fSensor.interval;
		every.value = light_bits(report, fSensor.least.bit, fSensor.least.size);
		light_write(report, &every);
	}
	const bool sent = fHub->sendCommand(kGroup, 1, fInstance, kSetFeature, report, fSensor.featureBytes) == kIOReturnSuccess;
	memset(report, 0, sizeof(report));
	if (sent && fHub->getResponse(kGroup, 1, fInstance, kGetFeature, &number, 1, report, sizeof(report), &got) == kIOReturnSuccess &&
	    got <= sizeof(report)) {
		setProperty("BladeLightFeatureAfter", report, got);
	}
	return sent;
}

// On the controller's own thread: no questions to the controller from here.
void
BladeLight::eventReceived(UInt8 group, UInt8 target, UInt8 instance, UInt8 command, UInt8 *data, UInt16 length)
{
	uint64_t milli = 0;
	if (group != kGroup || target != 1 || instance != fInstance || command != 0) {
		return;
	}
	if (light_read(&fSensor, data, length, &milli)) {
		const UInt32 n = length < sizeof(fRaw) ? length : (UInt32)sizeof(fRaw);
		memcpy(fRaw, data, n);
		fRawLength = n;
		if (milli > fHighest) {
			fHighest = milli;
		}
		fMilli = milli;
		fReports = fReports + 1;
	} else if (Motion m; fTurning && motion_read(&fMotion, data, length, &m)) {
		fMoved = (UInt64)(UInt16)m.x | (UInt64)(UInt16)m.y << 16 | (UInt64)(UInt16)m.z << 32;
		fMotionReports = fMotionReports + 1;
	} else {
		fOthers = fOthers + 1;
	}
}

void
BladeLight::tick(IOTimerEventSource *)
{
	static const UInt8 places[] = { 6, 7, 8, 2 };           // 6 on this laptop, by Linux's list; the others only if it is not there
	if (fInstance == 0) {
		for (UInt8 place : places) {
			if (find(place)) {
				fInstance = place;
				break;
			}
		}
		if (fInstance == 0) {
			say("no light sensor found");
			return;
		}
		setProperty("BladeLightInstance", fInstance, 8);
		const IOReturn r = fHub->registerEvent(this, kRegistry, kGroup, fInstance);
		fListening = r == kIOReturnSuccess;
		say(!fListening ? "the controller refused to send readings" : wake(false) ? "switched on" : "the sensor could not be switched on");
		if (!fListening) {
			return;
		}
	}
	const UInt32 reports = fReports;
	fTimer->setTimeoutMS(kTickMS);
	turning();
	if (reports != 0 && !fOffered) {
		fOffered = true;
		int on = 1;
		PE_parse_boot_argn("blade-autobright", &on, sizeof(on));
		fEvents = on ? BladeLightEvents::make(this) : nullptr;
		setProperty("BladeLightService", fEvents != nullptr ? "offered to macOS" : on ? "macOS's part did not start" : "switched off");
	}
	if (fEvents != nullptr && light_news(&fNews, fMilli, kTickMS)) {
		fEvents->tell(fNews.lux);
		fTold++;
	}
	if (++fRound % (1000 / kTickMS) != 0) {
		return;                                         // the rest once a second
	}
	if (reports != fShown) {
		if (fShown == 0) {
			say("readings arrive");
		}
		setProperty("BladeLightTold", fTold, 32);
		fShown = reports;
		setProperty("BladeLux", fMilli, 64);
		setProperty("BladeLuxHighest", fHighest, 64);
		setProperty("BladeLightRaw", fRaw, fRawLength);
		setProperty("BladeLightReports", reports, 32);
	}
	if (fOthers) {
		setProperty("BladeLightOtherReports", fOthers, 32);
	}
	if (reports == 0 && fRound == 10 * (1000 / kTickMS)) {
		say(wake(true) ? "no reading in ten seconds; asked for regular ones" : "no reading in ten seconds");
	}
}

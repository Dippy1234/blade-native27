// SPDX-License-Identifier: GPL-2.0-only
// Turns the laptop's picture by itself, from the accelerometer that sits next to the light sensor. Part of BladeLight.cpp: the controller
// sends both sensors' reports to one listener. Only while the screen lies on the keyboard (the controller's own word, "tablet"); in every
// other shape the picture is upright and the sensor is off. IOGraphics is asked in the way System Settings does (IOServiceRequestProbe), so
// macOS itself does the turning. Not in Diagnose Mode (-v) and not with blade-turn=0.
// By hand, without sudo, as properties of BladeLight (tools/turn.sh): BladeTurnAuto true/false, BladeTurn 0/90/180/270,
// BladeTurnMap 0 to 7 (turn.h), BladeMotionWatch true (the sensor stays on in every shape, to look at its numbers).
#include "turn.h"

enum { kShapeGroup = 0x26, kShapeSources = 1, kShapeNow = 2, kSetTransform = 0x400 /* kIOFBSetTransform */, kHeldMS = 400, kRestMS = 1800 };

// The laptop's shape, asked once a second.
UInt32
BladeLight::shape()
{
	UInt8 answer[32] = {};
	UInt16 got = 0;
	UInt32 count = 0, now = 0;
	if (fShapeFailed >= 5) {
		return kUnknownShape;
	}
	if (!fShapeKnown) {
		if (fHub->getResponse(kShapeGroup, 1, 0, kShapeSources, nullptr, 0, answer, sizeof(answer), &got) != kIOReturnSuccess || got < 8) {
			fShapeFailed++;
			return kUnknownShape;
		}
		memcpy(&count, answer, 4);
		memcpy(&fShapeSource, answer + 4, 4);
		setProperty("BladeShapeSources", answer, got < sizeof(answer) ? got : (UInt32)sizeof(answer));
		if (count == 0) {
			fShapeFailed = 5;
			return kUnknownShape;
		}
		fShapeKnown = true;
	}
	if (fHub->getResponse(kShapeGroup, 1, 0, kShapeNow, (const UInt8 *)&fShapeSource, 4, answer, sizeof(answer), &got) != kIOReturnSuccess || got < 4) {
		fShapeFailed++;
		return kUnknownShape;
	}
	fShapeFailed = 0;
	memcpy(&now, answer, 4);
	return now;
}

// The accelerometer on, or as it was found.
bool
BladeLight::motion(bool on)
{
	const UInt8 number = fMotion.reporting.report;
	UInt8 report[sizeof(fMotionFound)] = {};
	UInt16 got = 0;
	if (!fMotion.reporting.found || fMotion.featureBytes == 0 || fMotion.featureBytes > sizeof(report)) {
		return false;
	}
	if (!fMotionKept) {
		if (fHub->getResponse(kGroup, 1, fInstance, kGetFeature, &number, 1, report, sizeof(report), &got) != kIOReturnSuccess ||
		    got < fMotion.featureBytes || got > sizeof(report) || report[0] != number) {
			return false;
		}
		memcpy(fMotionFound, report, sizeof(report));
		fMotionKept = true;
		setProperty("BladeMotionFeature", report, got);
	}
	memcpy(report, fMotionFound, sizeof(report));
	if (on) {
		light_write(report, &fMotion.reporting);
		if (fMotion.power.found && fMotion.power.report == number) {
			light_write(report, &fMotion.power);
		}
		if (fMotion.interval.found && fMotion.interval.report == number) {
			LightField every = fMotion.interval;
			every.value = kTickMS;
			light_write(report, &every);
		}
	}
	return fHub->sendCommand(kGroup, 1, fInstance, kSetFeature, report, fMotion.featureBytes) == kIOReturnSuccess;
}

static IOService *
kept(IOService **where, const char *name)
{
	if (*where == nullptr) {
		OSDictionary *match = IOService::serviceMatching(name);
		*where = match ? IOService::copyMatchingService(match) : nullptr;       // with a reference, kept
		OSSafeReleaseNULL(match);
	}
	return *where;
}

// macOS's display wrangler: 4 lit, 3 dimmed, less is dark. (The framebuffer's own power state stays 0 with our driver.)
bool
BladeLight::lit()
{
	return kept(&fWrangler, "IODisplayWrangler") != nullptr && fWrangler->getPowerState() >= 3;
}

// Asks for a turn, if the screen is lit and turned another way now. True: it was asked, or the picture is that way already.
bool
BladeLight::turn(UInt8 way, const char *why)
{
	IOService *to = kept(&fScreen, "XnuAppleIntelFramebuffer");
	if (to == nullptr || way == kNoTurn || fRest != 0) {
		return false;
	}
	OSObject *options = to->copyProperty("IOFBProbeOptions"), *said = to->copyProperty("IOFBTransform");
	OSNumber *can = OSDynamicCast(OSNumber, options), *is = OSDynamicCast(OSNumber, said);
	const bool able = can != nullptr && (can->unsigned32BitValue() & kSetTransform);
	const UInt32 now = is ? is->unsigned32BitValue() & 0x70 : 0;
	OSSafeReleaseNULL(options);
	OSSafeReleaseNULL(said);
	if (!able || !lit()) {
		return false;
	}
	if (now == way) {
		return true;
	}
	fRest = kRestMS;                        // macOS needs about a second for it
	const IOReturn r = to->requestProbe(kSetTransform | (IOOptionBits)way << 16);
	setProperty("BladeTurnAsked", way, 32);
	setProperty("BladeTurns", ++fTurns, 32);
	IOLog("blade-turn: %s: from %#x to %#x, %#x\n", why, now, way, r);
	return true;
}

// Every kTickMS, on our own thread.
void
BladeLight::turning()
{
	fRest = fRest > kTickMS ? fRest - kTickMS : 0;
	if (!fTurning) {
		return;
	}
	const bool awake = lit();
	if (fSinceShape >= 1000 && awake) {              // a dark screen: neither the controller nor the sensor has work
		fSinceShape = 0;
		const UInt32 now = shape();
		if (now != fShape || !fShapeTold) {
			fShapeTold = true;
			fShape = now;
			fUprightDue = now == kLaptop || now == kStage;
			fRule = TurnRule{ kNoTurn, 0 };
			setProperty("BladeShape", now == kShut ? "shut" : now == kLaptop ? "laptop" : now == kStage ? "stage" : now == kTablet ? "tablet" : "unknown");
			IOLog("blade-turn: the laptop's shape is %d\n", (int)now);
		}
	}
	fSinceShape += kTickMS;
	const bool wanted = awake && (fWatch || (fAuto && fShape == kTablet));
	if (wanted != fMotionOn && fMotionFailed < 5) {
		if (motion(wanted)) {
			fMotionOn = wanted;
			fMotionFailed = 0;
		} else if (++fMotionFailed == 5) {
			setProperty("BladeMotionState", "the sensor could not be switched");
		}
		if (fMotionFailed == 0) {
			setProperty("BladeMotionState", wanted ? "on" : "off");
		}
	}
	const UInt32 byHand = __atomic_exchange_n(&fByHand, kUnknownShape, __ATOMIC_ACQ_REL);
	if (byHand != kUnknownShape) {
		fRest = 0;
		turn(turn_of_degrees(byHand), "by hand");
	}
	const UInt32 reports = fMotionReports;
	if (reports != fMotionSeen) {
		fMotionSeen = reports;
		const UInt64 packed = fMoved;           // written in one piece by the controller's thread
		const Motion m = { (SInt16)(packed & 0xffff), (SInt16)(packed >> 16 & 0xffff), (SInt16)(packed >> 32 & 0xffff) };
		const UInt8 way = turn_steady(&fRule, turn_wanted(m.x, m.y, m.z, fMap), kTickMS, kHeldMS);
		if (fAuto && fShape == kTablet) {
			turn(way, "held");
		}
		if (fRound % (1000 / kTickMS) == 0) {
			const SInt32 all[3] = { m.x, m.y, m.z };
			char text[48];
			snprintf(text, sizeof(text), "%d %d %d", (int)all[0], (int)all[1], (int)all[2]);
			setProperty("BladeMotion", text);
			setProperty("BladeMotionWay", way == kNoTurn ? "none" : way == kUpright ? "upright" : way == kTurn90 ? "90" : way == kTurn180 ? "180" : "270");
			setProperty("BladeMotionReports", reports, 32);
		}
	}
	// Back on the keyboard's side: upright, once. A turn that the owner chooses afterwards in System Settings stays.
	if (fAuto && fUprightDue && fRest == 0) {
		fUprightDue = !turn(kUpright, "no tablet any more");
	}
}

// Any program of the owner's may ask: it only turns the picture.
IOReturn
BladeLight::setProperties(OSObject *properties)
{
	OSDictionary *all = OSDynamicCast(OSDictionary, properties);
	bool known = false;
	if (all == nullptr) {
		return kIOReturnBadArgument;
	}
	if (OSBoolean *on = OSDynamicCast(OSBoolean, all->getObject("BladeTurnAuto"))) {
		fAuto = on->isTrue();
		setProperty("BladeTurnAuto", fAuto);
		known = true;
	}
	if (OSBoolean *on = OSDynamicCast(OSBoolean, all->getObject("BladeMotionWatch"))) {
		fWatch = on->isTrue();
		known = true;
	}
	if (OSNumber *map = OSDynamicCast(OSNumber, all->getObject("BladeTurnMap"))) {
		fMap = map->unsigned32BitValue() & 7;
		setProperty("BladeTurnMap", fMap, 32);
		known = true;
	}
	if (OSNumber *way = OSDynamicCast(OSNumber, all->getObject("BladeTurn"))) {
		if (turn_of_degrees(way->unsigned32BitValue()) == kNoTurn) {
			return kIOReturnBadArgument;
		}
		__atomic_exchange_n(&fByHand, way->unsigned32BitValue(), __ATOMIC_ACQ_REL);
		known = true;
	}
	return known ? kIOReturnSuccess : kIOReturnUnsupported;
}

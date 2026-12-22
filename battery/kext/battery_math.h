// SPDX-License-Identifier: GPL-2.0-only
// What the Surface's controller says about the battery, and what macOS wants to hear. No kernel calls: tests/test_battery.py runs it.
// The layouts are ACPI's _BIX and _BST, as in Linux's drivers/power/supply/surface_battery.c.
#pragma once
#include <stdint.h>
#include <string.h>

struct __attribute__((packed)) BatteryDetails {
	uint8_t revision;
	uint32_t unit, designCapacity, fullCapacity, technology, designVoltage, warnCapacity, lowCapacity, cycles, accuracy,
	    maxSampling, minSampling, maxAverage, minAverage, step1, step2;
	char model[21], serial[11], type[5], maker[21];
};
struct __attribute__((packed)) BatteryNow {
	uint32_t state, rate, remaining, voltage;
};
static_assert(sizeof(BatteryDetails) == 119 && sizeof(BatteryNow) == 16, "the controller's own layouts");

static constexpr uint32_t kBatteryUnknown = 0xffffffff;
static constexpr int kMinutesUnknown = 65535;                   // what macOS shows as "calculating"

struct BatteryView {
	bool ok, external, charging, full;
	unsigned percent, voltage, remaining, capacity, design, cycles;   // mV, mAh
	int amperage, minutes;                                            // mA, below zero while it empties
};

static inline unsigned
batteryMilliampHours(uint32_t value, uint32_t unit, uint32_t millivolts)
{
	if (value == kBatteryUnknown) {
		return 0;
	}
	return unit ? value : (unsigned)((uint64_t)value * 1000 / millivolts);
}

// rate: the caller's smoothed rate, in the battery's own unit
static inline BatteryView
batteryView(const BatteryDetails &d, const BatteryNow &n, uint32_t charger, uint32_t rate)
{
	BatteryView v = {};
	v.minutes = kMinutesUnknown;
	if (d.revision != 0 || d.unit > 1 || d.fullCapacity == 0 || d.fullCapacity > 1000000 || n.remaining > 1000000 ||
	    n.voltage < 3000 || n.voltage > 30000 || (n.state & 3) == 3) {
		return v;
	}
	const bool rated = n.rate != kBatteryUnknown && n.rate < 1000000;
	const uint32_t design = d.designVoltage >= 3000 && d.designVoltage <= 30000 ? d.designVoltage : n.voltage;
	const uint64_t percent = ((uint64_t)n.remaining * 100 + d.fullCapacity / 2) / d.fullCapacity;
	v.ok = true;
	v.external = charger != 0;
	v.charging = v.external && (n.state & 2);
	v.percent = percent > 100 ? 100 : (unsigned)percent;
	v.full = v.external && !v.charging && v.percent >= 99;
	v.voltage = n.voltage;
	v.remaining = batteryMilliampHours(n.remaining, d.unit, design);
	v.capacity = batteryMilliampHours(d.fullCapacity, d.unit, design);
	v.design = batteryMilliampHours(d.designCapacity, d.unit, design);
	v.cycles = d.cycles == kBatteryUnknown ? 0 : d.cycles;
	if (rated) {
		const int current = (int)batteryMilliampHours(n.rate, d.unit, n.voltage);
		v.amperage = n.state & 2 ? current : n.state & 1 ? -current : 0;
	}
	if (rate != 0 && rate < 1000000) {
		uint64_t left = kMinutesUnknown;
		if (v.charging) {
			left = n.remaining >= d.fullCapacity ? 0 : (uint64_t)(d.fullCapacity - n.remaining) * 60 / rate;
		} else if (!v.external && (n.state & 1)) {
			left = (uint64_t)n.remaining * 60 / rate;
		}
		v.minutes = left > 5999 ? kMinutesUnknown : (int)left;
	}
	return v;
}

// A quarter of the new value each time; it starts afresh when charging turns into emptying or the reverse.
static inline uint32_t
batterySmooth(uint32_t before, uint32_t now, bool sameDirection)
{
	if (now == kBatteryUnknown || now >= 1000000) {
		return 0;
	}
	return before == 0 || !sameDirection ? now : (uint32_t)(((uint64_t)before * 3 + now + 2) / 4);
}

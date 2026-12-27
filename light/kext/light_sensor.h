// SPDX-License-Identifier: GPL-2.0-only
// Finds the ambient light sensor, and the accelerometer, in a HID report descriptor (HID Usage Tables, chapter Sensors): where the readings
// are, and the two switches that turn one on. No kernel calls here, so the tests run it as an ordinary program.
#pragma once
#include <stdint.h>
#include <string.h>

enum {
	kLightSensor = 0x200041, kIlluminance = 0x2004d1, kReportingState = 0x200316, kAllEvents = 0x200841,
	kAccelerometer = 0x200073, kAccelerationX = 0x200453, kAccelerationY = 0x200454, kAccelerationZ = 0x200455,
	kPowerState = 0x200319, kFullPower = 0x200851, kInterval = 0x20030e, kLeastInterval = 0x200304,
};

struct LightField {
	uint8_t report;         // 0: reports have no number
	uint16_t bit, size;     // from the start of the report, its number included
	uint32_t value;         // the switches: what to write
	int8_t exponent;        // the reading: times ten to this
	bool found, sign;
};

struct LightSensor {
	LightField lux, reporting, power, interval, least;
	LightField across, away;        // an accelerometer: y and z; its x is in lux
	uint16_t featureBytes;  // of the report the switches are in
};

struct LightGlobals {
	uint32_t page, size, count;
	int32_t low, high;
	uint8_t report, exponent;
};

// The first sensor of this kind, with its first reading; second and third: 0 for none.
static inline bool
sensor_parse(const uint8_t *d, uint32_t length, uint32_t kind, uint32_t first, uint32_t second, uint32_t third, LightSensor *out)
{
	enum { kUsages = 32, kDepth = 16, kStack = 4 };
	LightGlobals g = {}, stack[kStack];
	uint32_t usage[kUsages], usages = 0, low = 0, depth = 0, stacked = 0, inside = 0, sensors = 0;
	uint16_t bits[2][256] = {};     // input and feature reports, by number
	memset(out, 0, sizeof(*out));
	for (uint32_t at = 0; at < length;) {
		const uint8_t head = d[at++];
		if (head == 0xfe) {             // a long item
			if (at + 2 > length) {
				return false;
			}
			at += 2u + d[at];
			continue;
		}
		const uint32_t n = (head & 3) == 3 ? 4 : head & 3;
		if (n > length - at) {
			return false;
		}
		uint32_t u = 0;
		for (uint32_t i = 0; i < n; i++) {
			u |= (uint32_t)d[at + i] << (8 * i);
		}
		at += n;
		const int32_t s = n == 1 ? (int8_t)u : n == 2 ? (int16_t)u : (int32_t)u;
		const uint32_t full = n == 4 ? u : g.page << 16 | u;
		switch (head & 0xfc) {
		case 0x04: g.page = u & 0xffff; break;
		case 0x14: g.low = s; break;
		case 0x24: g.high = s; break;
		case 0x54: g.exponent = u & 15; break;
		case 0x74: g.size = u; break;
		case 0x84: g.report = (uint8_t)u; break;
		case 0x94: g.count = u; break;
		case 0xa4:
			if (stacked == kStack) {
				return false;
			}
			stack[stacked++] = g;
			break;
		case 0xb4:
			if (stacked == 0) {
				return false;
			}
			g = stack[--stacked];
			break;
		case 0x08:
			if (usages < kUsages) {
				usage[usages++] = full;
			}
			break;
		case 0x18: low = full; break;
		case 0x28:
			for (uint32_t v = low; v <= full && usages < kUsages; v++) {
				usage[usages++] = v;
			}
			break;
		case 0xa0:                      // a collection opens
			depth++;
			if (inside == 0 && usages && usage[usages - 1] == kind) {
				inside = depth;
				sensors++;
			}
			usages = 0;
			break;
		case 0xc0:
			if (depth == 0) {
				return false;
			}
			if (inside == depth) {
				inside = 0;
			}
			depth--;
			usages = 0;
			break;
		case 0x80:
		case 0xb0: {
			const bool feature = (head & 0xfc) == 0xb0;
			uint16_t *next = &bits[feature][g.report];
			if (g.size > 32 || g.count > 4096 || *next + g.size * g.count > 8 * 256) {
				return false;
			}
			const uint16_t start = (uint16_t)(*next + (g.report ? 8 : 0));
			*next = (uint16_t)(*next + g.size * g.count);
			if (inside && sensors == 1 && !(u & 1)) {       // the first such sensor; not constant
				LightField f = { g.report, start, (uint16_t)g.size, 0,
					(int8_t)(g.exponent > 7 ? g.exponent - 16 : g.exponent), true, g.low < 0 };
				for (uint32_t i = 0; i < usages; i++) {
					LightField *reading = usage[i] == first ? &out->lux : second && usage[i] == second ? &out->across :
					    third && usage[i] == third ? &out->away : nullptr;
					if (!feature && (u & 2) && i < g.count && reading != nullptr && !reading->found) {
						*reading = f;
						reading->bit = (uint16_t)(start + i * g.size);
					}
					if (feature && (u & 2) && i < g.count && (usage[i] == kInterval || usage[i] == kLeastInterval)) {
						LightField *t = usage[i] == kInterval ? &out->interval : &out->least;
						*t = f;
						t->bit = (uint16_t)(start + i * g.size);
					}
					// The switches are lists of choices: the number to write is the wished one's place in the list. Lists that say
					// they begin at 0 are counted from 1 all the same: this laptop answered 6 for the power state (list of six, the
					// last is "off"), 1 for a built-in sensor (the first) and 2 for "ready" (the second). Linux knows the same fault
					// of Microsoft's (HID_SENSOR_HUB_ENUM_QUIRK).
					if (feature && !(u & 2) && (usage[i] == kAllEvents || usage[i] == kFullPower)) {
						f.value = (g.low == 0 ? 1 : (uint32_t)g.low) + i;
						(usage[i] == kAllEvents ? out->reporting : out->power) = f;
					}
				}
			}
			usages = 0;
			break;
		}
		case 0x90: usages = 0; break;
		default: break;
		}
	}
	// The usage that names a list (0x200316, 0x200319) is on the collection around it, so its own choices identify it.
	if (!out->lux.found || out->lux.size == 0) {
		return false;
	}
	if (out->reporting.found) {
		out->featureBytes = (uint16_t)((bits[1][out->reporting.report] + 7) / 8 + (out->reporting.report ? 1 : 0));
	}
	return true;
}

static inline bool
light_parse(const uint8_t *d, uint32_t length, LightSensor *out)
{
	return sensor_parse(d, length, kLightSensor, kIlluminance, 0, 0, out);
}

// All three directions, in one report.
static inline bool
motion_parse(const uint8_t *d, uint32_t length, LightSensor *out)
{
	return sensor_parse(d, length, kAccelerometer, kAccelerationX, kAccelerationY, kAccelerationZ, out) && out->across.found && out->away.found &&
	    out->across.size && out->away.size && out->across.report == out->lux.report && out->away.report == out->lux.report;
}

static inline uint32_t
light_bits(const uint8_t *report, uint32_t bit, uint32_t size)
{
	uint32_t v = 0;
	for (uint32_t i = 0; i < size; i++) {
		v |= (uint32_t)(report[(bit + i) / 8] >> ((bit + i) % 8) & 1) << i;
	}
	return v;
}

static inline void
light_write(uint8_t *report, const LightField *f)
{
	for (uint32_t i = 0; i < f->size; i++) {
		const uint8_t mask = (uint8_t)(1u << ((f->bit + i) % 8));
		uint8_t *byte = &report[(f->bit + i) / 8];
		*byte = (uint8_t)((*byte & ~mask) | (f->value >> i & 1 ? mask : 0));
	}
}

// The reading in thousandths of a lux; false if this is not the light sensor's report.
static inline bool
light_read(const LightSensor *s, const uint8_t *report, uint32_t length, uint64_t *milli)
{
	const LightField *f = &s->lux;
	if (length == 0 || (f->report && report[0] != f->report) || (uint32_t)f->bit + f->size > length * 8) {
		return false;
	}
	const uint32_t raw = light_bits(report, f->bit, f->size);
	if (f->sign && (raw >> (f->size - 1) & 1)) {
		*milli = 0;                     // below nothing is dark
		return true;
	}
	uint64_t v = (uint64_t)raw * 1000;
	for (int e = f->exponent; e > 0; e--) {
		v = v > UINT64_MAX / 10 ? UINT64_MAX : v * 10;
	}
	for (int e = f->exponent; e < 0; e++) {
		v /= 10;
	}
	*milli = v;
	return true;
}

// What macOS is told: whole lux, at once when it changed and otherwise once a second, so that its averages keep running.
struct LightNews { uint32_t lux, quiet; bool any; };

static inline bool
light_news(LightNews *n, uint64_t milli, uint32_t passed)
{
	const uint64_t whole = milli / 1000 + (milli % 1000 >= 500);
	const uint32_t lux = whole > 200000 ? 200000 : (uint32_t)whole;         // twice full sunlight
	n->quiet += passed;
	if (n->any && lux == n->lux && n->quiet < 1000) {
		return false;
	}
	*n = LightNews{ lux, 0, true };
	return true;
}

// One direction in thousandths of the earth's pull, at most 32 times it.
static inline int32_t
motion_part(const uint8_t *report, const LightField *f)
{
	int64_t v = light_bits(report, f->bit, f->size);
	if (f->sign && (v >> (f->size - 1) & 1)) {
		v -= (int64_t)1 << f->size;
	}
	v *= 1000;
	for (int e = f->exponent; e > 0 && v < INT64_MAX / 10 && v > INT64_MIN / 10; e--) {
		v *= 10;
	}
	for (int e = f->exponent; e < 0; e++) {
		v /= 10;
	}
	return (int32_t)(v > 32000 ? 32000 : v < -32000 ? -32000 : v);
}

struct Motion { int32_t x, y, z; };

static inline bool
motion_read(const LightSensor *s, const uint8_t *report, uint32_t length, Motion *out)
{
	const LightField *f[3] = { &s->lux, &s->across, &s->away };
	for (const LightField *one : f) {
		if (!one->found || length == 0 || (one->report && report[0] != one->report) || (uint32_t)one->bit + one->size > length * 8) {
			return false;
		}
	}
	*out = Motion{ motion_part(report, f[0]), motion_part(report, f[1]), motion_part(report, f[2]) };
	return true;
}

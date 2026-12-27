// SPDX-License-Identifier: GPL-2.0-only
// SurfaceTHC's fingers (VoodooInput 1.1.7's event) as a HID touch screen's report. No kernel calls: tests/touch_report.cpp runs it.
#pragma once
#include <stdint.h>

constexpr uint32_t kVoodooInputMessage = 12345;
constexpr uint32_t kFingers = 4;            // SurfaceTHC finds up to four
constexpr uint32_t kTouchMax = 32767;       // both axes, from the screen's top left
// "Touch valid". Without it IOHIDEventDriver calls the contact a hand (3), not a finger (2), and the Dock takes only fingers.
// Set for a lifted finger too, or the Dock would not see the end of the tap.
constexpr uint8_t kReal = 4;
constexpr int64_t kTouchJump = 8192;        // farther than this in one frame is another finger, not the same one

struct VoodooCoordinates { uint32_t x, y; uint8_t pressure, width; };
struct VoodooTransducer {
	uint64_t timestamp;
	int32_t fingerType;
	uint32_t secondaryId;
	int32_t type;
	bool isValid, isPhysicalButtonDown, isTransducerActive, supportsPressure;
	VoodooCoordinates current, previous;
	uint32_t maxPressure;
};
struct VoodooEvent {
	uint8_t contact_count;
	uint64_t timestamp;
	VoodooTransducer transducers[10];
};
static_assert(sizeof(VoodooTransducer) == 56 && sizeof(VoodooEvent) == 576, "SurfaceTHC sends 0x240 bytes");

struct TouchFinger {
	uint8_t state;          // bit 0 the tip touches, bit 1 in range, bit 2 a real finger (always)
	uint8_t id;
	uint16_t x, y;
} __attribute__((packed));
struct TouchReport {
	TouchFinger finger[kFingers];
	uint8_t count;
} __attribute__((packed));
static_assert(sizeof(TouchReport) == 25, "the descriptor's 25 bytes");

// One finger: tip switch, in range, touch valid, five bits of padding, contact identifier, x, y (absolute).
#define TOUCH_FINGER \
	0x05, 0x0d, 0x09, 0x22, 0xa1, 0x02, \
	0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x03, 0x09, 0x42, 0x09, 0x32, 0x09, 0x47, 0x81, 0x02, \
	0x95, 0x05, 0x81, 0x03, \
	0x25, 0x0f, 0x75, 0x08, 0x95, 0x01, 0x09, 0x51, 0x81, 0x02, \
	0x05, 0x01, 0x26, 0xff, 0x7f, 0x75, 0x10, 0x95, 0x01, \
	0x55, 0x0d, 0x65, 0x11, 0x35, 0x00, 0x46, 0xe0, 0x0b, 0x09, 0x30, 0x81, 0x02, \
	0x46, 0xee, 0x07, 0x09, 0x31, 0x81, 0x02, \
	0x55, 0x00, 0x65, 0x00, 0x45, 0x00, \
	0xc0

const uint8_t kTouchDescriptor[] = {
	0x05, 0x0d, 0x09, 0x04, 0xa1, 0x01,     // a touch screen
	TOUCH_FINGER, TOUCH_FINGER, TOUCH_FINGER, TOUCH_FINGER,
	0x05, 0x0d, 0x15, 0x00, 0x25, kFingers, 0x75, 0x08, 0x95, 0x01, 0x09, 0x54, 0x81, 0x02,     // how many touch
	0xc0,
};

// The panel's place of every finger, as a place in a picture that macOS turned: its lower edge is at the panel's right for 0x30, at the left
// for 0x50, at the top for 0x60 (metal/kext/pointer_turn.h).
static inline TouchReport
touchTurned(TouchReport r, uint32_t turn)
{
	for (TouchFinger &f : r.finger) {
		const uint16_t x = f.x, y = f.y, right = (uint16_t)(kTouchMax - x), low = (uint16_t)(kTouchMax - y);
		f.x = turn == 0x30 ? low : turn == 0x50 ? y : turn == 0x60 ? right : x;
		f.y = turn == 0x30 ? x : turn == 0x50 ? right : turn == 0x60 ? low : y;
	}
	return r;
}

static inline bool
touchDown(const TouchReport &r)
{
	return r.count != 0;
}

static inline int64_t
touchApart(const TouchFinger &a, uint32_t x, uint32_t y)
{
	int64_t dx = (int64_t)a.x - x, dy = (int64_t)a.y - y;
	return dx * dx + dy * dy;
}

// The next report. A finger keeps its slot and identifier while it touches: SurfaceTHC numbers them anew when one lifts,
// so each is matched to the nearest one of the report before, closest pair first. A finger that lifts stays where it was.
static inline TouchReport
touchReport(const VoodooEvent &event, const TouchReport &last)
{
	uint32_t x[kFingers], y[kFingers], n = 0;
	for (uint32_t i = 0; i < event.contact_count && i < 10 && n < kFingers; i++) {
		const VoodooTransducer &t = event.transducers[i];
		if (t.isValid && t.isTransducerActive) {
			x[n] = t.current.x > kTouchMax ? kTouchMax : t.current.x;
			y[n] = t.current.y > kTouchMax ? kTouchMax : t.current.y;
			n++;
		}
	}
	TouchReport next = last;
	for (uint32_t s = 0; s < kFingers; s++) {
		next.finger[s].state = kReal;
	}
	uint32_t placed = 0;
	for (uint32_t round = 0; round < n; round++) {
		int64_t best = kTouchJump * kTouchJump;
		uint32_t finger = 0, slot = kFingers;
		for (uint32_t i = 0; i < n; i++) {
			for (uint32_t s = 0; !(placed & 1u << i) && s < kFingers; s++) {
				if ((last.finger[s].state & 1) && !(next.finger[s].state & 1) && touchApart(last.finger[s], x[i], y[i]) < best) {
					best = touchApart(last.finger[s], x[i], y[i]);
					finger = i;
					slot = s;
				}
			}
		}
		if (slot == kFingers) {
			break;
		}
		next.finger[slot] = { 3 | kReal, (uint8_t)slot, (uint16_t)x[finger], (uint16_t)y[finger] };
		placed |= 1u << finger;
	}
	// New fingers: a slot that was free before too, so a lift is always seen first.
	for (uint32_t i = 0; i < n; i++) {
		for (uint32_t s = 0; !(placed & 1u << i) && s < kFingers; s++) {
			if (!(last.finger[s].state & 1) && !(next.finger[s].state & 1)) {
				next.finger[s] = { 3 | kReal, (uint8_t)s, (uint16_t)x[i], (uint16_t)y[i] };
				placed |= 1u << i;
			}
		}
	}
	next.count = 0;
	for (uint32_t s = 0; s < kFingers; s++) {
		next.finger[s].id = (uint8_t)s;
		next.count += next.finger[s].state & 1;
	}
	return next;
}

// The accelerometer's description, the direction the picture belongs in, and the fingers on a turned picture.
#include <stdio.h>
#include <stdlib.h>
#include "../light/kext/light_sensor.h"
#include "../light/kext/turn.h"
#include "../touch/kext/touch_report.h"
#include "../metal/kext/pointer_turn.h"
#include "../metal/kext/turned_modes.h"
#include "turn_sensors.h"
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
struct Point { int x, y; };
// From the picture to the panel (across x down pixels), as the pointer goes there.
static Point panel(Point p, uint32_t turn, int across, int down) {
	const TurnedPlace t = pointerTurnedPlace(turn, p.x, p.y, 1, 1, across, down);
	return {t.x, t.y};
}
int main(void) {
	LightSensor light, s;
	CHECK(light_parse(kSensors, sizeof kSensors, &light) && light.lux.report == 0x89 && !light.across.found && light.featureBytes == 17);
	CHECK(motion_parse(kSensors, sizeof kSensors, &s));
	CHECK(s.lux.report == 0xa1 && s.across.report == 0xa1 && s.away.report == 0xa1);
	CHECK(s.lux.size == 16 && s.across.bit == s.lux.bit + 16 && s.away.bit == s.lux.bit + 32 && s.lux.exponent == -3 && s.lux.sign);
	CHECK(s.reporting.found && s.reporting.report == 0xa1 && s.reporting.value == 2 && s.power.found && s.power.value == 2 && s.interval.found && s.least.found);
	CHECK(s.featureBytes > 9 && s.featureBytes <= 64);
	printf("switches: %u bytes, reading from bit %u\n", s.featureBytes, s.lux.bit);
	uint8_t r[16] = {0xa1};
	const uint32_t at = s.lux.bit / 8, whole = at + 6;
	const int16_t v[3] = {-12, -998, 45};
	memcpy(r + at, v, 6);
	Motion m = {};
	CHECK(s.lux.bit % 8 == 0 && motion_read(&s, r, whole, &m) && m.x == -12 && m.y == -998 && m.z == 45);
	CHECK(!motion_read(&s, r, whole - 1, &m) && !motion_read(&s, r, 0, &m));
	r[0] = 0x89;
	CHECK(!motion_read(&s, r, whole, &m));
	uint64_t lux;
	r[0] = 0xa1;
	CHECK(!light_read(&light, r, whole, &lux));
	CHECK(!motion_parse(kSensors, 300, &s) && !motion_parse(kSensors, 0, &s));
	srand(27);
	for (int n = 0; n < 60000; n++) {               // damaged descriptions: no fault, nothing read outside the report
		size_t len = 1 + (size_t)rand() % sizeof kSensors;
		uint8_t *d = (uint8_t *)malloc(len);
		memcpy(d, kSensors, len);
		for (int k = rand() % 6; k > 0; k--) d[(size_t)rand() % len] = (uint8_t)rand();
		if (motion_parse(d, (uint32_t)len, &s)) {
			size_t l = (size_t)rand() % 40;
			uint8_t *q = (uint8_t *)malloc(l ? l : 1);
			memset(q, rand(), l ? l : 1);
			if (motion_read(&s, q, (uint32_t)l, &m)) CHECK(abs(m.x) <= 32000 && abs(m.y) <= 32000 && abs(m.z) <= 32000);
			free(q);
		}
		free(d);
	}
	// Whatever edge is down, "down" in the turned picture points to it.
	static const struct { int x, y; uint8_t turn; } way[] = {{0, -1000, kUpright}, {1000, 0, kTurn90}, {0, 1000, kTurn180}, {-1000, 0, kTurn270}};
	for (auto &w : way) {
		CHECK(turn_wanted(w.x, w.y, 0, 0) == w.turn);
		CHECK(turn_wanted(w.x * 6 / 10, w.y * 6 / 10, -800, 0) == w.turn);        // leaning back
		CHECK(turn_wanted(w.x / 5, w.y / 5, -980, 0) == kNoTurn);                 // nearly flat
		Point top = panel({500, 10}, w.turn, 2400, 1600), low = panel({500, 20}, w.turn, 2400, 1600);
		CHECK((low.x - top.x) * 100 == w.x && (low.y - top.y) * 100 == -w.y);      // the panel counts its lines downwards
	}
	CHECK(turn_wanted(700, -700, 0, 0) == kNoTurn && turn_wanted(0, 0, 0, 0) == kNoTurn && turn_wanted(0, -2000, 0, 0) == kNoTurn);
	CHECK(turn_wanted(0, -1000, 0, kMapY) == kTurn180 && turn_wanted(-1000, 0, 0, kMapX) == kTurn90 && turn_wanted(-1000, 0, 0, kMapSwap) == kUpright);
	for (uint32_t map = 0; map < 8; map++) {        // every way the sensor can sit has all four directions
		uint32_t seen = 0;
		for (auto &w : way) seen |= 1u << (turn_wanted(w.x, w.y, 0, map) >> 4);
		CHECK(seen == (1u << 0 | 1u << 3 | 1u << 6 | 1u << 5));
	}
	TurnRule rule = {kNoTurn, 0};
	CHECK(turn_steady(&rule, kTurn90, 200, 600) == kNoTurn && turn_steady(&rule, kTurn90, 200, 600) == kNoTurn && turn_steady(&rule, kTurn90, 200, 600) == kNoTurn);
	CHECK(turn_steady(&rule, kTurn90, 200, 600) == kTurn90 && turn_steady(&rule, kTurn90, 200, 600) == kTurn90);
	CHECK(turn_steady(&rule, kNoTurn, 200, 600) == kNoTurn && turn_steady(&rule, kNoTurn, 9000, 600) == kNoTurn && turn_steady(&rule, kNoTurn, 200, 600) == kNoTurn);
	CHECK(turn_of_degrees(270) == kTurn270 && turn_of_degrees(45) == kNoTurn);
	// A finger on the panel lands on what the picture shows there.
	static const uint32_t turns[] = {0, 0x30, 0x60, 0x50};
	for (uint32_t turn : turns) for (int n = 0; n < 2000; n++) {
		const int wide = turn & 0x10 ? 1600 : 2400, high = turn & 0x10 ? 2400 : 1600;
		const Point p = {rand() % wide, rand() % high}, at = panel(p, turn, 2400, 1600);
		TouchReport t = {};
		t.finger[1] = {7, 1, (uint16_t)((at.x + 0.5) * 32767 / 2400), (uint16_t)((at.y + 0.5) * 32767 / 1600)};
		const TouchFinger f = touchTurned(t, turn).finger[1];
		CHECK(abs((int)((double)f.x * wide / 32767) - p.x) <= 1 && abs((int)((double)f.y * high / 32767) - p.y) <= 1 && f.state == 7 && f.id == 1);
	}
	// The pointer: every dot of its picture lands where that dot of the desktop is, and the hot spot stays under it.
	uint32_t from[12 * 20], to[12 * 20];
	for (uint32_t i = 0; i < 240; i++) from[i] = i + 1;
	for (uint32_t turn : turns) {
		const uint32_t wide = turn & 0x10 ? 20 : 12;
		pointerTurnedPicture(turn, from, 12, 20, to);
		const TurnedPlace corner = pointerTurnedPlace(turn, 300, 40, 12, 20, 2400, 1600);
		for (int y = 0; y < 20; y++) for (int x = 0; x < 12; x++) {
			const Point at = panel({300 + x, 40 + y}, turn, 2400, 1600);
			CHECK(to[(at.y - corner.y) * (int)wide + at.x - corner.x] == from[y * 12 + x]);
		}
	}
	// The numbers of the turned sizes lead back to the turn and the size; the upright ones (1 to 99, 100, from 200) are none.
	for (int32_t larger = -1; larger < 10; larger++) for (uint32_t turn : turns) if (turn) {
		const int32_t mode = turnedNumber(turn, larger);
		CHECK(turnedBits(mode) == turn && turnedLarger(mode) == larger);
	}
	for (int32_t mode = 0; mode < 500; mode++) if (mode <= 100 || (mode > 103 && mode < 130) || mode > 159) CHECK(turnedStep(mode) == 0 && turnedBits(mode) == 0);
	puts("OK");
	return 0;
}

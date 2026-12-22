// touch/kext/touch_report.h with made-up fingers: identity, lifts, order, limits, and the descriptor's size.
#include <assert.h>
#include <stdio.h>
#include <initializer_list>
#include "../touch/kext/touch_report.h"
struct P { uint32_t x, y; bool on = true; };
static VoodooEvent frame(std::initializer_list<P> ps) {
	VoodooEvent e = {};
	for (P p : ps) { auto &t = e.transducers[e.contact_count++]; t.isValid = true; t.isTransducerActive = p.on; t.current.x = p.x; t.current.y = p.y; }
	return e;
}
int main() {
	TouchReport r = {};
	r = touchReport(frame({{1000, 2000}}), r);
	assert(r.count == 1 && r.finger[0].state == 3 && r.finger[0].x == 1000 && r.finger[0].y == 2000);
	r = touchReport(frame({{20000, 20000}, {1100, 2100}}), r);              // the new finger comes first in the list
	assert(r.count == 2 && r.finger[0].x == 1100 && r.finger[1].x == 20000);
	r = touchReport(frame({{20100, 20000}}), r);                            // the first lifts; the second keeps its slot
	assert(r.count == 1 && r.finger[0].state == 0 && r.finger[0].x == 1100 && r.finger[1].state == 3 && r.finger[1].x == 20100);
	r = touchReport(frame({{20100, 20000, false}}), r);                     // SurfaceTHC's end: listed, not active
	assert(r.count == 0 && r.finger[1].state == 0);
	r = touchReport(frame({{100, 100}}), r);
	r = touchReport(frame({{30000, 30000}}), r);                            // a jump is a lift and another finger
	assert(r.count == 1 && r.finger[0].state == 0 && r.finger[1].state == 3);
	r = touchReport(frame({}), r);
	r = touchReport(frame({{0, 0}, {9000, 0}, {18000, 0}, {27000, 0}, {5, 30000}}), r);     // four at most
	assert(r.count == 4);
	r = touchReport(frame({}), r);
	r = touchReport(frame({{4000000000u, 40000}}), r);
	assert(r.finger[0].x == 32767 && r.finger[0].y == 32767);
	TouchReport c = {};                                                     // two fingers crossing slowly keep their slots
	c = touchReport(frame({{10000, 10000}, {14000, 14000}}), c);
	for (int i = 1; i <= 40; i++) c = touchReport(frame({{14000u - 100 * i, 14000}, {10000u + 100 * i, 10000}}), c);
	assert(c.count == 2 && c.finger[0].x == 14000 && c.finger[0].y == 10000 && c.finger[1].x == 10000);
	uint32_t bits = 0, size = 0, count = 0; int depth = 0;                  // the descriptor's input bits are the report's
	for (size_t i = 0; i < sizeof(kTouchDescriptor);) {
		uint8_t h = kTouchDescriptor[i], n = (h & 3) == 3 ? 4 : h & 3; uint32_t v = 0;
		for (int k = 0; k < n; k++) v |= (uint32_t)kTouchDescriptor[i + 1 + k] << 8 * k;
		switch (h & 0xfc) { case 0x74: size = v; break; case 0x94: count = v; break; case 0x80: bits += size * count; break;
			case 0xa0: depth++; break; case 0xc0: depth--; break; }
		i += 1 + n;
	}
	assert(bits == sizeof(TouchReport) * 8 && depth == 0);
	puts("touch report: all checks passed");
}

// Two linked filters of a removed operation (sandbox_dead_filters): dropped as a deny, unless something retained leads to them.
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "darwin27/sandbox_profile.h"
#include "darwin27/sandbox_table.h"
static void put(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
enum { AUX = 1, OPS = 0x10 + 2 * AUX, NODES = (OPS + 2 * 204 + 7) & ~7, COUNT = 7, SIZE = NODES + 8 * COUNT + 16 };
static void node(unsigned char *p, unsigned n, unsigned filter, unsigned yes, unsigned no) {
    unsigned char *q = p + NODES + 8 * n; q[0] = 0; q[1] = (unsigned char)filter; put(q + 2, 0); put(q + 4, yes); put(q + 6, no); }
static void make(unsigned char *p) {            // 0 deny, 1 allow, 2 domain -> 3 or 4 (names) -> allow or deny, 5 an ordinary filter, 6 another unsupported one
    memset(p, 0, SIZE); put(p + 2, COUNT); p[4] = 204; p[6] = AUX;
    for (unsigned i = 0; i < 204; i++) put(p + OPS + 2 * i, 0);
    p[NODES] = 1; p[NODES + 1] = 5; p[NODES + 8] = 1;
    node(p, 2, 111, 3, 4); node(p, 3, 110, 1, 0); node(p, 4, 110, 0, 1); node(p, 5, 1, 1, 0); node(p, 6, 110, 1, 0);
    put(p + OPS + 2 * sandbox_drop[0], 2); put(p + OPS + 2 * 20, 5); }
int main(void) {
    unsigned char p[SIZE], q[SIZE]; size_t length; unsigned why; static const unsigned char deny[8] = { 1, 5 };
    make(p); assert(sandbox_profile_adapt(p, SIZE, &sandbox_layout, &length, &why) == SANDBOX_ADAPTED && why == 0);
    size_t at = (OPS + 2 * 200 + 7) & ~7; assert(p[4] == 200 && length == SIZE - (NODES - at) && sandbox_u16(p + 2) == COUNT);
    for (unsigned n = 2; n < 7; n++) assert((memcmp(p + at + 8 * n, deny, 8) == 0) == (n != 5));
    assert(p[at] == 1 && p[at + 8] == 1 && p[at + 9] == 0);
    for (int k = 0; k < 2; k++) {               // a retained operation, or a retained filter, leads into the middle: refused, and nothing written
        make(p); if (k) node(p, 5, 1, 3, 0); else put(p + OPS + 2 * 20, 4);
        memcpy(q, p, SIZE); assert(sandbox_profile_adapt(p, SIZE, &sandbox_layout, &length, &why) == SANDBOX_REFUSED && why == SANDBOX_REASON_FILTER && length == SIZE);
        assert(memcmp(p, q, SIZE) == 0); }
    puts("sandbox dead OK"); return 0; }

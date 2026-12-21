/* Host test: Apple's 26 Recovery profiles (198 operations) grown to the 25G342 kext's 200 (rootprobe/darwin27). */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "darwin27/sandbox_profile.h"
#include "darwin27/sandbox_table.h"

static size_t make(unsigned char *p, unsigned extra) {
    memset(p, 0, 4096);
    p[2] = 3;                    /* three nodes */
    p[4] = 198;
    p[5] = (unsigned char)extra; /* entries before the operation table: moves where it starts */
    size_t ops = 0x10 + 2 * (size_t)extra;
    for (unsigned i = 0; i < 198; i++) p[ops + 2 * i] = (unsigned char)(i % 3);
    size_t nodes = (ops + 396 + 7) & ~(size_t)7;
    unsigned char *n = p + nodes;
    n[0] = 0; n[1] = 5; n[4] = 1; n[6] = 2;              /* filter 5, edges to nodes 1 and 2 */
    n[8] = 1; n[11] = 0x80; n[12] = 0x15; n[13] = 199;   /* terminal, inline message-filter modifier */
    n[16] = 1; n[19] = 0x80; n[20] = 0x02;               /* terminal, another modifier */
    memcpy(n + 24, "TAILDATA", 8);
    return nodes + 32;
}

static void check(unsigned extra, int moves) {
    unsigned char p[4096], copy[4096], out[4200];
    size_t size = make(p, extra), length;
    unsigned reason;
    memcpy(copy, p, sizeof(p));
    assert(sandbox_profile_grow_plan(p, size, &sandbox_layout_recovery, &length, &reason) == SANDBOX_ADAPTED);
    assert(!memcmp(p, copy, size));                       /* the plan writes nothing */
    assert(length == size + (moves ? 8 : 0));
    unsigned char *q = moves ? out : p;
    sandbox_profile_grow(p, size, &sandbox_layout_recovery, q);
    size_t ops = 0x10 + 2 * (size_t)extra, nodes = (ops + 400 + 7) & ~(size_t)7, old_nodes = (ops + 396 + 7) & ~(size_t)7;
    assert(q[4] == 200 && q[2] == 3);
    for (unsigned i = 0; i < 200; i++) {
        unsigned from = sandbox_layout_recovery.op_source[i];
        unsigned want = from == SANDBOX_MIG_NONE ? 0 : from % 3;
        assert(q[ops + 2 * i] == want && q[ops + 2 * i + 1] == 0);
    }
    /* By name, not by position: iokit-open-service is 67 in the Recovery and 66 in 25G342, hid-control 61 and 60,
     * qtn-user 60 and 152, and 25G342's qtn-exec pair (150, 151) take the default entry. */
    assert(q[ops + 2 * 66] == 67 % 3 && q[ops + 2 * 60] == 61 % 3 && q[ops + 2 * 61] == 62 % 3);
    assert(q[ops + 2 * 152] == 60 % 3 && q[ops + 2 * 150] == 0 && q[ops + 2 * 151] == 0);
    assert(!memcmp(q + nodes, copy + old_nodes, 13));        /* nodes kept, up to the renumbered operation */
    assert(q[nodes + 13] == 201);                            /* message filter 199 -> 201 */
    assert(!memcmp(q + nodes + 14, copy + old_nodes + 14, 18));
    assert(!memcmp(q + nodes + 24, "TAILDATA", 8));
}

int main(void) {
    for (unsigned extra = 0; extra < 8; extra++) {
        size_t ops = 0x10 + 2 * (size_t)extra;
        check(extra, ((ops + 400 + 7) & ~(size_t)7) != ((ops + 396 + 7) & ~(size_t)7));
    }
    /* Anything but 198 operations passes untouched; a modifier below the operation count is refused. */
    unsigned char p[4096];
    size_t size = make(p, 0), length;
    unsigned reason;
    p[4] = 200;
    assert(sandbox_profile_grow_plan(p, size, &sandbox_layout_recovery, &length, &reason) == SANDBOX_PASS);
    size = make(p, 0);
    p[((0x10 + 396 + 7) & ~7) + 13] = 10;
    assert(sandbox_profile_grow_plan(p, size, &sandbox_layout_recovery, &length, &reason) == SANDBOX_REFUSED);
    puts("sandbox grow OK");
    return 0;
}

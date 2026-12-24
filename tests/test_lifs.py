"""Disks through FSKit: rootprobe/darwin27/lifs.inc makes lifs' messages as long as fskitd of 27.3.1 checks them for."""
import re,struct,subprocess,tempfile,unittest
from pathlib import Path

# id: the length without strings that 25G342's lifs sends (kernel header, 8 more than a program's), and what fskitd of 27.3.1 demands
# (a program's header). Read from both programs' code, 2026-12-24. Those with strings: the longest.
SIZES={0x29a:(0x888,0x8a0),0x29b:(0x74,0x6c),0x29c:(0x74,0x6c),0x29d:(0x70,0x68),0x29e:(0x9c,0x94),0x29f:(0x1a0,0x1b8),0x2a1:(0x530,0x548),
       0x2a2:(0x574,0x58c),0x2a3:(0x530,0x548),0x2a4:(0x47c,0x494),0x2a5:(0xa0,0xb8),0x2a6:(0xc0,0xd8),0x2a7:(0x74,0x8c),0x2a8:(0x74,0x8c),
       0x2a9:(0x944,0x95c),0x2aa:(0x4b8,0x4d0),0x2ab:(0x88,0xa0),0x2ac:(0x938,0x950),0x2ad:(0x4b8,0x4d0),0x2ae:(0x70,0x88),0x2af:(0x4bc,0x4d4),
       0x2b0:(0x128,0x140),0x2b1:(0x70,0x88),0x2b2:(0x8c,0xa4),0x2b3:(0x90,0x88),0x2b5:(0x7c,0x74),0x2b7:(0x70,0x68),0x2b8:(0x70,0x6c),
       0x2b9:(0x74,0x8c),0x2ba:(0x104,0x11c),0x2bb:(0x78,0x90),0x2bc:(0xf8,0x110),0x2bd:(0x508,0x520),0x2be:(0x118,0x130),0x2bf:(0x70,0x68),
       0x2c0:(0x88,0x80),0x2c1:(0x90,0x88)}

HARNESS=r'''
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef int mach_msg_return_t; typedef uint32_t mach_msg_size_t;
typedef struct { uint32_t msgh_bits, msgh_size; uint64_t remote, local; uint32_t voucher; int32_t msgh_id; } mach_msg_header_t;
typedef struct { uint32_t val[8]; } audit_token_t;
#define MACH_SEND_NO_BUFFER 0x1000000d
#define Z_WAITOK 0
static int held, full, answer; static uint8_t seen[0x1000]; static uint32_t length;
static void *kalloc_data(size_t n, int f) { if (full) return 0; held++; return malloc(n); }
static void kfree_data(void *p, size_t n) { held--; free(p); }
static void *current_task(void) { return &held; }
static void task_get_audit_token(void *t, audit_token_t *o) { assert(t == &held); for (int i = 0; i < 8; i++) o->val[i] = 0xa0d17000u + (uint32_t)i; }
static mach_msg_return_t mach_msg_send_from_kernel_proper(mach_msg_header_t *m, mach_msg_size_t n) { length = n; memcpy(seen, m, n); return answer; }
#include "lifs.inc"
int main(int argc, char **argv) {
	static uint8_t m[0x1000], before[0x1000];
	for (int i = 0; i < 0x1000; i++) m[i] = (uint8_t)(i * 13 + 5);
	for (int a = 1; a + 2 < argc; a += 3) {
		uint32_t id = (uint32_t)strtoul(argv[a], 0, 0), sent = (uint32_t)strtoul(argv[a + 1], 0, 0), wanted = (uint32_t)strtoul(argv[a + 2], 0, 0);
		((mach_msg_header_t *)m)->msgh_id = (int32_t)id; memcpy(before, m, sizeof(m));
		for (answer = 0; answer < 2; answer++) {
			assert(blade_lifs_send((mach_msg_header_t *)m, sent) == answer);
			assert(length == wanted + 8 && !memcmp(seen, m, sent) && !memcmp(before, m, sizeof(m)) && !held);
			uint32_t last[8]; memcpy(last, seen + sent, sizeof(last));
			if (length - sent == 32) for (uint32_t i = 0; i < 8; i++) assert(last[i] == 0xa0d17000u + i);
			else if (length - sent == 4) assert(last[0] == 0x7fffffff && id == 0x2b8);
			else assert(length == sent);
		}
	}
	answer = 0; full = 1;
	((mach_msg_header_t *)m)->msgh_id = 0x29a; length = 0;
	assert(blade_lifs_send((mach_msg_header_t *)m, 0x888) == MACH_SEND_NO_BUFFER && !length);
	((mach_msg_header_t *)m)->msgh_id = 0x2b8;      /* reclaim needs no memory */
	assert(blade_lifs_send((mach_msg_header_t *)m, 0x70) == 0 && length == 0x74);
	puts("ok"); return 0;
}
'''

class Lifs(unittest.TestCase):
    def test_every_message_has_the_wanted_length(self):
        clang=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
        if not clang.exists():self.skipTest('no compiler for macOS programs')
        with tempfile.TemporaryDirectory() as t:
            c=Path(t)/'t.c';c.write_text(HARNESS)
            subprocess.run([str(clang),'-Wall','-Wno-unused-parameter','-Werror','-I','rootprobe/darwin27','-o',f'{t}/t',str(c)],check=True)
            words=[hex(x) for i,(a,b) in SIZES.items() for x in (i,a,b)]
            self.assertEqual(subprocess.run([f'{t}/t',*words],capture_output=True,text=True).stdout,'ok\n')

    def test_only_lifs_is_redirected(self):
        text=Path('tools/collection_probe.py').read_text()
        self.assertIn("im.ident == 'com.apple.filesystems.lifs': name = {LIFS_SEND",text)
        self.assertEqual(text.count("'_blade_lifs_send'"),1)

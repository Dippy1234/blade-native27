"""rootprobe/darwin27/disk_images.inc on its own: what the 25G342 kext is given for each program's call."""
import subprocess,tempfile,unittest
from pathlib import Path

HARNESS=r'''
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef uint32_t UInt32;
static UInt32 OSBitOrAtomic(UInt32 bit, volatile UInt32 *word) { UInt32 old = *word; *word |= bit; return old; }
#define ORIGINAL(name)
#include "disk_images.inc"
static uint8_t seen[0x840]; static int calls, selected;
static int kext(struct x27_di_arguments *a, uint32_t size) {
	calls++;
	if (!a->structure || a->structure_size != size || *(uint32_t *)a->structure != 9) return 0xe00002c2;
	memcpy(seen, a->structure, size); return 0;
}
int x27_di_create_original(void *c, void *r, struct x27_di_arguments *a) { return kext(a, 0x840); }
int x27_di_connect_original(void *c, void *r, struct x27_di_arguments *a) { return kext(a, 0x440); }
int x27_di_method_original(void *c, uint32_t s, struct x27_di_arguments *a, void *d, void *t, void *r) { selected = (int)s; return s < 5 ? 0 : 0xe00002c2; }
static int ports, released; static uint32_t last;
void iokit_release_port_send(void *port) { assert(port); released++; }
int x27_di_port_original(void *c, void *p, uint32_t type, uint32_t r) { ports++; last = type; return type < X27_DI_DEPTH(c) ? 0 : 0xe00002c7; }
typedef int call(void *, void *, struct x27_di_arguments *);
static int send(call *f, uint32_t version, uint8_t flags, uint32_t size, uint8_t *data) {
	for (int i = 0; i < 0x840; i++) data[i] = (uint8_t)(i * 7 + 1);
	memcpy(data, &version, 4); data[7] = flags;
	struct x27_di_arguments a = { .structure = data, .structure_size = size };
	return f(0, 0, &a);
}
int main(void) {
	uint8_t data[0x840], sent[0x840];
	for (int flags = 0; flags < 8; flags++) {
		assert(send(x27_di_create, 11, (uint8_t)flags, 0x840, data) == 0);
		assert(seen[0] == 9 && seen[7] == (flags & 3));
		for (int i = 4; i < 0x840; i++) assert(i == 7 || seen[i] == (uint8_t)(i * 7 + 1));
		assert(send(x27_di_connect, 11, (uint8_t)flags, 0x440, data) == 0);
		assert(seen[0] == 9 && seen[7] == flags);          /* only the version changes on connecting */
		assert(send(x27_di_create, 9, (uint8_t)flags, 0x840, data) == 0 && seen[7] == flags);   /* 27.2.1: untouched */
	}
	for (uint32_t v = 0; v < 64; v++) if (v != 9 && v != 11) {
		assert(send(x27_di_create, v, 0, 0x840, data) && send(x27_di_connect, v, 0, 0x440, data));
		memcpy(&sent, data, 4); assert(*(uint32_t *)sent == v);
	}
	assert(send(x27_di_create, 11, 0, 0x83f, data) && data[0] == 11 && send(x27_di_connect, 11, 0, 0x43f, data) && data[0] == 11);
	struct x27_di_arguments none = { 0 }; assert(x27_di_create(0, 0, &none) && x27_di_connect(0, 0, &none));
	for (uint32_t s = 0; s < 12; s++) { selected = -1; int e = x27_di_method(0, s, &none, 0, 0, 0);
		assert(s == 5 ? (!e && selected == -1) : (selected == (int)s && !e == (s < 5))); }
	uint8_t client[0x160] = { 0 }; int port;
	for (uint32_t depth = 0; depth < 40; depth++) {
		client[0xd8] = (uint8_t)depth; ports = released = 0;
		for (uint32_t i = 0; i < depth; i++) assert(!x27_di_port(client, &port, i, 0) && last == i);
		assert(ports == (int)depth && !released);           /* the kext's own ports go to the kext */
		int e = x27_di_port(client, &port, depth, 0);
		assert(depth ? (!e && ports == (int)depth && released == 1) : (e && !released));
		assert(x27_di_port(client, &port, depth + 1, 0));   /* only one more */
	}
	puts("ok"); return 0;
}
'''

class DiskImages(unittest.TestCase):
    def test_versions(self):
        with tempfile.TemporaryDirectory() as t:
            c=Path(t)/'t.c';c.write_text(HARNESS)
            clang=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
            if not clang.exists():self.skipTest('no compiler for macOS programs')
            subprocess.run([clang,'-Wall','-Wno-unused-parameter','-I','rootprobe/darwin27','-o',f'{t}/t',c],check=True)
            self.assertEqual(subprocess.check_output([f'{t}/t'],text=True).split('\n')[-2],'ok')

if __name__=='__main__':unittest.main()

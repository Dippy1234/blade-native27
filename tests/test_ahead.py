"""rootprobe/darwin27/ahead.h: the list of what a start reads. A damaged or foreign list must be refused, whatever is in it."""
import subprocess,tempfile,unittest
from pathlib import Path
HARNESS=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ahead.h"
static uint32_t sum(uint32_t c, const void *p, size_t n) { const uint8_t *b = p; c = ~c; while (n--) { c ^= *b++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0); } return ~c; }
static struct blade_ahead_run run[BLADE_AHEAD_RUNS];
int main(void) {
	uint32_t n = 0;
	/* joined: touching, overlapping, inside; not joined: another file, a gap, too long */
	n = blade_ahead_add(run, n, 100, 1, 10, 6); n = blade_ahead_add(run, n, 100, 1, 16, 4); assert(n == 1 && run[0].page == 10 && run[0].pages == 10);
	n = blade_ahead_add(run, n, 100, 1, 8, 5); n = blade_ahead_add(run, n, 100, 1, 12, 2); assert(n == 1 && run[0].page == 8 && run[0].pages == 12);
	n = blade_ahead_add(run, n, 100, 2, 20, 1); n = blade_ahead_add(run, n, 100, 1, 21, 1); assert(n == 3);
	n = blade_ahead_add(run, n, 100, 3, 0, 600); assert(n == 6 && run[3].pages == 256 && run[5].page == 512 && run[5].pages == 88);
	assert(blade_ahead_add(run, n, 100, 1, 5, 0) == n && blade_ahead_add(run, n, 100, 1, UINT32_MAX, 2) == n);
	assert(blade_ahead_add(run, 100, 100, 9, 5, 5) == 100);
	/* random reads: every page asked for is in the list, nothing is asked for that nobody read, no piece is too long */
	srand(7); static uint8_t want[4][8192], have[4][8192]; n = 0;
	for (int i = 0; i < 3000; i++) { uint32_t f = rand() % 4, p = rand() % 7000, k = 1 + rand() % 400; if (i % 3) p = p / 2; for (uint32_t j = 0; j < k; j++) want[f][p + j] = 1; n = blade_ahead_add(run, n, BLADE_AHEAD_RUNS, f, p, k); }
	for (uint32_t i = 0; i < n; i++) { assert(run[i].pages && run[i].pages <= BLADE_AHEAD_LONGEST); for (uint32_t j = 0; j < run[i].pages; j++) have[run[i].file][run[i].page + j] = 1; }
	assert(!memcmp(want, have, sizeof(want)));
	assert(blade_ahead_private("/Users/x/a") && blade_ahead_private("/System/Volumes/Data/Users/x") && blade_ahead_private("/Volumes/S/a") && blade_ahead_private("") && blade_ahead_private("usr"));
	assert(!blade_ahead_private("/usr/lib/dyld") && !blade_ahead_private("/System/Volumes/Data/Library/a") && !blade_ahead_private("/UsersX/a"));
	/* a whole list */
	static uint8_t file[4096]; struct blade_ahead_head *h = (void *)file; struct blade_ahead_run *r = (void *)(h + 1); const char *name[BLADE_AHEAD_FILES];
	const char names[] = "/usr/lib/dyld\0/sbin/launchd"; memcpy(h->magic, "BLAHEAD1", 8); h->files = 2; h->runs = 3; h->names = sizeof(names); strcpy(h->kernel, "K-1");
	r[0] = (struct blade_ahead_run){0, 1, 2}; r[1] = (struct blade_ahead_run){1, 0, 256}; r[2] = (struct blade_ahead_run){0, 9, 1}; memcpy(r + 3, names, sizeof(names));
	const uint64_t size = sizeof(*h) + 36 + sizeof(names);
#define SEAL() (h->sum = sum(0, h + 1, size - sizeof(*h)))
	SEAL(); assert(blade_ahead_good(h, size, "K-1", sum, name) && !strcmp(name[1], "/sbin/launchd"));
	assert(!blade_ahead_good(h, size, "K-2", sum, name) && !blade_ahead_good(h, size - 1, "K-1", sum, name) && !blade_ahead_good(h, 10, "K-1", sum, name));
	r[1].file = 2; SEAL(); assert(!blade_ahead_good(h, size, "K-1", sum, name)); r[1].file = 1;
	r[1].pages = 257; SEAL(); assert(!blade_ahead_good(h, size, "K-1", sum, name)); r[1].pages = 0; SEAL(); assert(!blade_ahead_good(h, size, "K-1", sum, name)); r[1].pages = 256;
	h->files = 3; SEAL(); assert(!blade_ahead_good(h, size, "K-1", sum, name)); h->files = 1; SEAL(); assert(!blade_ahead_good(h, size, "K-1", sum, name)); h->files = 2;
	file[size - 1] = 'x'; SEAL(); assert(!blade_ahead_good(h, size, "K-1", sum, name)); file[size - 1] = 0;
	memcpy(r + 3, "/Volumes/dyld", 13); SEAL(); assert(!blade_ahead_good(h, size, "K-1", sum, name)); memcpy(r + 3, names, sizeof(names)); SEAL(); assert(blade_ahead_good(h, size, "K-1", sum, name));
	/* any one changed byte is refused */
	for (uint64_t i = 0; i < size; i++) { uint8_t *c = malloc(size); memcpy(c, file, size); c[i] ^= 0x41; (void)blade_ahead_good((void *)c, size, "K-1", sum, name); if (i < 24 || i >= 64) assert(!blade_ahead_good((void *)c, size, "K-1", sum, name)); free(c); }
	puts("ok"); return 0;
}
'''
class Ahead(unittest.TestCase):
    def test_list(self):
        clang=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
        if not clang.exists():self.skipTest('no compiler for macOS programs')
        with tempfile.TemporaryDirectory() as t:
            (Path(t)/'t.c').write_text(HARNESS)
            for extra in (['-O2'],['-O1','-fsanitize=undefined','-fsanitize-trap=undefined']):
                subprocess.run([str(clang),'-Wall','-Werror',*extra,'-I','rootprobe/darwin27','-o',f'{t}/t',f'{t}/t.c'],check=True)
                self.assertEqual(subprocess.run([f'{t}/t'],capture_output=True,text=True).stdout,'ok\n')
    def test_off_in_diagnose_mode(self):
        t=Path('rootprobe/darwin27/ahead.inc').read_text();start=t[t.index('\nblade_ahead_start(void)\n'):]
        self.assertLess(start.index('"-v"'),start.index('kalloc_data'));self.assertIn('wanted == 0',start)
        self.assertEqual(t.count('vnode_hold(vp)'),2);self.assertEqual(t.count('vnode_drop('),3)  # the learnt files (dropped after saving, or unused), the fetched ones
if __name__=='__main__':unittest.main()

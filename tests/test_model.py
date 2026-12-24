"""rootprobe/darwin27/model.inc: another model name only when the boot-arg gives a proper one."""
import subprocess,tempfile,unittest
from pathlib import Path
HARNESS=r"""
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
static const char *arg;
#define ORIGINAL(name)
static bool PE_parse_boot_argn(const char *k, void *to, int size) { if (!arg || strcmp(k, "blade-model")) return false; strlcpy(to, arg, (size_t)size); return true; }
#include "model.inc"
int x27_model_original(void *p, char *n, int s) { if (n && s > 0) strlcpy(n, "MSFT0,2", (size_t)s); return 1; }
int main(int c, char **v) { char n[64] = "?", t[5] = "?"; arg = c > 1 ? v[1] : 0; int r = x27_model(0, n, 64), q = x27_model(0, t, 5); x27_model(0, 0, 0); printf("%d%d %s %s", r, q, n, t); return 0; }
"""
class Model(unittest.TestCase):
    def test_model(self):
        with tempfile.TemporaryDirectory() as t:
            (Path(t)/'h.c').write_text(HARNESS)
            subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang','-Wall','-Werror','-I','rootprobe/darwin27','-o',Path(t)/'h',Path(t)/'h.c'],check=True)
            say=lambda *a:subprocess.run([Path(t)/'h',*a],capture_output=True,text=True,check=True).stdout
            self.assertEqual(say('Mac17,11'),'11 Mac17,11 Mac1')
            self.assertEqual(say('MacBookPro16,2'),'11 MacBookPro16,2 MacB')
            self.assertEqual(say('SurfaceLaptopStudio1964,1'),'11 SurfaceLaptopStudio1964,1 Surf')
            for bad in ((),('',),('Mac',),('Mac17',),('Mac17,',),('17,11',),('Mac17,11x',),('Mac17,11,2',),('A'*50+'1,1',)):
                self.assertEqual(say(*bad),'11 MSFT0,2 MSFT',bad)
if __name__=='__main__':unittest.main()

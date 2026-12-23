"""BladeLid: what a reading means (lid/kext/lid_policy.h), and that its words are the ones the kernel knows."""
import re,subprocess,tempfile,unittest
from pathlib import Path
import lid_kext
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
CODE='''#include "lid_policy.h"
#include <stdio.h>
int main(int n,char **v){for(int k=1;k<n;k++){LidPolicy p={};for(const char *c=v[k];*c;c++)putchar(".CO"[lidLook(&p,*c=='1')]);putchar('\\n');}}'''
class Lid(unittest.TestCase):
    @unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
    def test_readings(self):
        with tempfile.TemporaryDirectory() as d:
            Path(d,'a.cpp').write_text(CODE)
            subprocess.run([CLANG,'-x','c++','-std=c++17','-Wall','-Werror','-Ilid/kext',d+'/a.cpp','-o',d+'/a'],check=True)
            said=subprocess.run([d+'/a','11100110','000','0011','0101','1'],capture_output=True,text=True,check=True).stdout.split()
        # normal; always closed: nothing; closed at the start, then opened: nothing to undo
        self.assertEqual(said,['...C.O.C','...','....','..CO','.'])
    def test_words(self):
        driver=set(re.findall(r'"(blade-lid-\w+)"',Path('lid/kext/BladeLid.cpp').read_text()))
        kernel=set(re.findall(r'"(blade-lid-\w+)"',Path('tools/root_mount.py').read_text()))
        self.assertEqual(driver,{'blade-lid-closed','blade-lid-open'});self.assertEqual(driver,kernel)
    def test_personality(self):
        p=lid_kext.info()['IOKitPersonalities']['BladeLid'];self.assertEqual((p['IONameMatch'],p['IOProviderClass']),('PNP0C0D','IOACPIPlatformDevice'))
if __name__=='__main__':unittest.main()

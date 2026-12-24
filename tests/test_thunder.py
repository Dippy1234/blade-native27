"""BladeThunder: what the chip's words mean, and that Apple's driver waits for the owner's word."""
import re,subprocess,tempfile,unittest
from pathlib import Path
import thunder_kext
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
CODE='''#include "thunder_state.h"
#include <stdio.h>
#include <stdlib.h>
int main(int n,char **v){printf("%#x %#x\\n",thunderForce(0),thunderForce(0x81abcdef));for(int k=1;k<n;k++)puts(thunderOwner((uint32_t)strtoul(v[k],0,0)));}'''
class Thunder(unittest.TestCase):
    @unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
    def test_words(self):
        with tempfile.TemporaryDirectory() as d:
            Path(d,'a.cpp').write_text(CODE)
            subprocess.run([CLANG,'-x','c++','-std=c++17','-Wall','-Werror','-Ithunder/kext',d+'/a.cpp','-o',d+'/a'],check=True)
            said=subprocess.run([d+'/a','0x80000005','0x4','0xffffffff'],capture_output=True,text=True,check=True).stdout.splitlines()
        self.assertEqual(said,['0x22000002 0x22abcdef',"the laptop's firmware",'nobody, macOS may','no answer'])
    def test_apple_waits(self):
        rule,=thunder_kext.RULE.values();code=Path('thunder/kext/BladeThunder.cpp').read_text()
        (key,value),=rule['IOPropertyMatch'].items()
        self.assertIs(value,True)
        # the property is set in one place only, begin(), which only an administrator's "start" reaches
        self.assertEqual(code.count(f'"{key}"'),1);self.assertIn(f'"{key}"',code[code.index('BladeThunder::begin()'):code.index('BladeThunder::setProperties')])
        self.assertEqual(len(re.findall(r'\bbegin\(\)',code)),3)
        self.assertLess(code.index('clientHasPrivilege'),code.index('result = begin()'))
        ours,=thunder_kext.info()['IOKitPersonalities'].values()
        self.assertEqual(ours['IOPCIMatch'],rule['IOPCIMatch']);self.assertNotIn('IOMatchCategory',rule);self.assertEqual(ours['IOMatchCategory'],'BladeThunder')
    @unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
    def test_monitor_words(self):
        # 2560x1440 at 60: pixel clock 241.50 MHz, 160 and 41 lines of gap; then a serial number and a name
        t=bytes([0x56,0x5e,0x00,0xa0,0xa0,0xa0,0x29,0x50])+bytes(10)
        text=lambda kind,s:bytes([0,0,0,kind,0])+(s+b'\n').ljust(13,b' ')
        e=bytes([0,255,255,255,255,255,255,0])+bytes(46)+t+text(0xff,b'SECRET')+text(0xfc,b'TEST 27')+bytes(18)+b'\0'
        e+=bytes([-sum(e)&255]);self.assertEqual(len(e),128)
        code='#include "monitor_words.h"\n#include <stdio.h>\nstatic uint8_t e[2][128]={{%s}};int main(){uint32_t w[2];e[1][0]=1;'%','.join(map(str,e))
        code+='for(int i=0;i<2;i++){MonitorWords m=monitorRead(e[i]);printf("%d %s %ux%u %u\\n",m.right,m.name,m.width,m.height,m.hertz);}'
        code+='uint32_t n=auxMessage(w,AUX_NATIVE_READ,0x21,1,0);printf("%u %08x\\n",n,w[0]);n=auxMessage(w,AUX_WRITE_MORE,0x50,1,0xab);printf("%u %08x %08x\\n",n,w[0],w[1]);'
        code+='w[0]=0x00112233;printf("%x %x\\n",auxByte(w,1),auxByte(w,3));}'
        with tempfile.TemporaryDirectory() as d:
            Path(d,'a.cpp').write_text(code)
            subprocess.run([CLANG,'-x','c++','-std=c++17','-Wall','-Werror','-Ithunder/kext',d+'/a.cpp','-o',d+'/a'],check=True)
            said=subprocess.run([d+'/a'],capture_output=True,text=True,check=True).stdout.splitlines()
        self.assertEqual(said,['1 TEST 27 2560x1440 60','0  0x0 0','4 90002100','5 40005000 ab000000','11 33'])
    def test_put_back(self):
        code=Path('thunder/kext/monitors.inc').read_text();look=code[code.index('monitorsLook'):]
        for name,at in (('tbt','HOT_TBT'),('tc','HOT_TC'),('mask','0x44474')):self.assertIn(f'g.write({at}, {name});',look)
        self.assertIn('monitorAwake(g, false)',look)
    def test_firmware_first(self):
        code=Path('thunder/kext/BladeThunder.cpp').read_text();b=code[code.index('BladeThunder::begin()'):]
        self.assertLess(b.index('fFirmware >> 31'),b.index('"blade-thunder"'))
if __name__=='__main__':unittest.main()

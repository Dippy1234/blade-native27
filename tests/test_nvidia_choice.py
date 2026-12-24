import subprocess,tempfile,unittest
from pathlib import Path
R=Path(__file__).resolve().parents[1]
CODE='''#include <stdio.h>
#include <stdbool.h>
#include "nvidia_choice.h"
int main(int c,char**v){return blade_of_application(v[1],v[2])?0:1;}
'''
START='''#include <IOKit/IOKitLib.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int runs,there,opens,busy,calls,closed,waits;static kern_return_t answer;
static io_service_t match(mach_port_t m,CFDictionaryRef d){CFStringRef c=(CFStringRef)CFDictionaryGetValue(d,CFSTR("IOProviderClass"));char n[64]="";CFStringGetCString(c,n,64,kCFStringEncodingUTF8);CFRelease(d);return !strcmp(n,"NVRMDisplay")?(runs?5:0):!strcmp(n,"NVRM")?(there?6:0):(abort(),0);}
static kern_return_t opened(io_service_t s,task_port_t t,uint32_t k,io_connect_t*c){if(s!=6||k)abort();*c=7;return opens?0:kIOReturnNotPrivileged;}
static kern_return_t call(mach_port_t c,uint32_t s,const uint64_t*a,uint32_t n,uint64_t*,uint32_t*){if(c!=7||s||n!=1||*a!=2)abort();calls++;if(busy){busy--;return kIOReturnBusy;}if(!answer)runs=1;return answer;}
#define IOServiceGetMatchingService match
#define IOServiceOpen opened
#define IOConnectCallScalarMethod call
#define IOServiceClose(c) closed++
#define IOObjectRelease(x) (void)(x)
#define usleep(x) waits++
#include "nvidia_start.h"
int main(int c,char**v){runs=atoi(v[1]);there=atoi(v[2]);opens=atoi(v[3]);busy=atoi(v[4]);answer=atoi(v[5])?kIOReturnNotPrivileged:0;bool r=blade_start_nvidia();printf("%d %d %d %d\\n",r,calls,closed,waits);}
'''
class NvidiaStart(unittest.TestCase):
    def test_start(self):
        with tempfile.TemporaryDirectory() as d:
            s=Path(d)/'s.mm';s.write_text(START);subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++','-w',f'-I{R}/metal',s,'-framework','IOKit','-framework','CoreFoundation','-o',Path(d)/'s'],check=True)
            #         runs, driver there, opens, times busy, refused    -> true, calls, closed, waits
            for case,want in (('1 1 1 0 0','1 0 0 0'),('0 0 1 0 0','0 0 0 0'),('0 1 0 0 0','0 0 0 0'),('0 1 1 0 0','1 1 1 0'),('0 1 1 7 0','1 8 1 7'),('0 1 1 0 1','0 1 1 0'),('0 1 1 9999 0','0 300 1 300')):
                self.assertEqual(subprocess.run([Path(d)/'s',*case.split()],capture_output=True,text=True,timeout=20).stdout.strip(),want,case)
    def test_built_in(self):
        import sys;sys.path.insert(0,str(R/'tools'));import metal_bundle as m
        self.assertIn('blade_start_nvidia()',m.changed(m.SOURCE/'XnuCpuMetalPlugin.mm',m.PLUGIN));self.assertIn('blade-nv-auto=1',(R/'tools/trial_stage.py').read_text());self.assertIn('blade-nv-auto',(R/'tools/nvidia_core.py').read_text())
class NvidiaChoice(unittest.TestCase):
    @classmethod
    def setUpClass(self):
        self.d=tempfile.TemporaryDirectory();s=Path(self.d.name)/'t.c';s.write_text(CODE);self.t=Path(self.d.name)/'t'
        subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang','-w',f'-I{R}/metal',s,'-o',self.t],check=True)
    def has(self,path,name):return subprocess.run([self.t,path,name]).returncode==0
    def test_application_and_its_helpers(self):
        self.assertTrue(self.has('/Applications/Geekbench 7.app/Contents/MacOS/Geekbench 7','Geekbench 7'))
        self.assertTrue(self.has('/Applications/Geekbench 7.app/Contents/Resources/geekbench_avx2','Geekbench 7'))
        self.assertTrue(self.has('/opt/bin/blender','blender'))
    def test_others(self):
        for p,n in (('/Applications/Geekbench 70.app/Contents/MacOS/x','Geekbench 7'),('/Applications/My Geekbench 7.app/Contents/MacOS/x','Geekbench 7'),
                    ('/Applications/Safari.app/Contents/MacOS/Safari',''),('/Applications/Safari.app/Contents/MacOS/Safari','Applications/Safari')):self.assertFalse(self.has(p,n),(p,n))
    def test_built_in(self):
        import sys;sys.path.insert(0,str(R/'tools'));import metal_bundle as m
        new=m.changed(m.SOURCE/'XnuCpuMetalPlugin.mm',m.PLUGIN)
        self.assertIn('{"newLibraryWithDAG:functions:error:"',new);self.assertIn('if (issetugid() || xcmIsWindowServer()) return false;',new)
if __name__=='__main__':unittest.main()

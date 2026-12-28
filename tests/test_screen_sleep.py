"""The screen's sleep: the light's order of switching (rootprobe/backlight.inc with a pretend chip), and input that wakes it."""
import re,struct,subprocess,tempfile,unittest
from pathlib import Path
import collection_probe as c
CODE=r'''
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <map>
#include <vector>
struct Chip{bool regs=true;std::map<uint32_t,uint32_t> r;std::vector<std::pair<uint32_t,uint32_t>> log;
 uint32_t read(uint32_t a){return r[a];}void write(uint32_t a,uint32_t v){log.push_back({a,v});r[a]=v;}} blade_gpu_chip;
typedef Chip blade_gpu;struct IOLock{int held;};static IOLock one;static IOLock *IOLockAlloc(){return &one;}
static void IOLockLock(IOLock *l){if(l->held++)__builtin_trap();}static void IOLockUnlock(IOLock *l){if(--l->held)__builtin_trap();}
static void IODelay(unsigned){}static uint32_t allowed=1;
static bool PE_parse_boot_argn(const char *n,void *to,size_t){if(!strcmp(n,"blade-screen-off")){memcpy(to,&allowed,4);return true;}return false;}
static void blade_say(const char *,...){}
#include "backlight.inc"
static int ended;extern "C" void blade_rest_lit(void){if(one.held||blade_screen_is_dark())__builtin_trap();ended++;} extern "C" void blade_apps_lit(void){if(one.held||blade_screen_is_dark())__builtin_trap();}   // a trial ends with the light, without the lock
#define CHECK(x) do{if(!(x)){printf("line %d: %s\\n",__LINE__,#x);return 1;}}while(0)
int main(){auto &r=blade_gpu_chip.r;const uint32_t PP=0xC7204,D=0xC8258;
 blade_screen_power(false);CHECK(blade_gpu_chip.log.empty());                  // before the light is known: nothing
 r[0xC8250]=1u<<31;r[0xC8254]=1000;r[D]=500;r[PP]=0x67;blade_backlight_calls k;CHECK(blade_backlight_start(&k));
 k.set(512);const uint32_t lit=r[D];CHECK(lit>400&&lit<600);
 blade_gpu_chip.log.clear();blade_screen_power(false);CHECK(r[D]==0&&r[PP]==0x63&&!ended&&blade_screen_is_dark());
 CHECK(blade_gpu_chip.log[0].first==PP);                                        // the switch first, then the strength
 size_t n=blade_gpu_chip.log.size();blade_screen_power(false);CHECK(blade_gpu_chip.log.size()==n);
 k.set(1024);CHECK(r[D]==0&&k.get()==1024);                                     // a change while asleep is kept for later
 blade_gpu_chip.log.clear();blade_screen_power(true);CHECK(r[D]==1000&&r[PP]==0x67&&blade_gpu_chip.log.back().first==PP&&ended==1&&!blade_screen_is_dark());
 n=blade_gpu_chip.log.size();blade_screen_power(true);CHECK(blade_gpu_chip.log.size()==n);
 allowed=0;blade_screen_power(false);CHECK(r[D]==1000);allowed=1;                // blade-screen-off=0
 r[PP]=0x63;blade_screen_power(false);blade_screen_power(true);CHECK(r[PP]==0x63);  // a switch that was off stays off
 puts("right");}
'''
class Light(unittest.TestCase):
    def test_order(self):
        with tempfile.TemporaryDirectory() as t:
            t=Path(t);(t/'a.cpp').write_text(CODE)
            subprocess.run(['mac-clang++','-std=c++17','-O1','-w','-Irootprobe',t/'a.cpp','-o',t/'a'],check=True)
            self.assertEqual(subprocess.run([t/'a'],capture_output=True,text=True).stdout,'right\n')
class Input(unittest.TestCase):
    def test_one_place(self):
        """The bytes are once in Apple's driver, in the answer for keyboards and pointers."""
        path=c.ROOT/'IOHIDFamily.kext/Contents/MacOS/IOHIDFamily'
        if not path.exists():self.skipTest('no driver')
        d=path.read_bytes();rows=[struct.unpack_from('>5I',d,8+20*i) for i in range(struct.unpack_from('>I',d,4)[0])]
        at,size=next(r[2:4] for r in rows if r[0]==0x1000007);call,old,new=c.TICKLES
        self.assertEqual(len(re.findall(re.escape(call)+b'\xe8.{4}'+re.escape(old),d[at:at+size],re.S)),1)
        self.assertEqual((len(old),old[:5],new[5:]),(len(new),new[:5],b'\x90'*3))
if __name__=='__main__':unittest.main()

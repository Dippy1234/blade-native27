"""debug.blade_speed: limits of what may be asked for, and what is written to the chip."""
import subprocess,tempfile,unittest
from pathlib import Path
class Speed(unittest.TestCase):
    def test_set(self):
        t=Path('rootprobe/darwin27/boot_log.inc').read_text();i=t.index('int blade_speed_now(void);');body=t[i:t.index('/* debug.blade_speed_auto 1',i)]
        c='''#include <stdint.h>
#include <stdio.h>
static uint64_t M770=1,M771=0x0108172f,M774=0x80002b04,blade_hwp_everyday=7;static int wrote;
static int rdmsr64_carefully(uint32_t m,uint64_t*v){*v=m==0x770?M770:m==0x771?M771:M774;return 0;}
static void blade_hwp_req_cpu(void*a){M774=*(uint64_t*)a;wrote++;}
static void mp_rendezvous_no_intrs(void(*f)(void*),void*a){f(a);}
'''+body+'''
#define CHECK(x) if(!(x)){printf("%s\\n",#x);return 1;}
int main(void){CHECK(blade_speed_now()==43128);CHECK(blade_speed_set(33200)==0&&M774==0xc8002104&&blade_hwp_everyday==0&&wrote==1);CHECK(blade_speed_now()==33200);
CHECK(blade_speed_set(48128)==22);CHECK(blade_speed_set(11128)==22);CHECK(blade_speed_set(33256)==22);CHECK(blade_speed_set(-1)==22);CHECK(blade_speed_set(0)==22);CHECK(wrote==1);
CHECK(blade_speed_set(47000)==0);M770=0;CHECK(blade_speed_now()==0&&blade_speed_set(33128)==45);return 0;}'''
        with tempfile.TemporaryDirectory() as d:
            Path(d,'t.c').write_text(c);sdk=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'
            r=subprocess.run(['mac-clang','-isysroot',str(sdk),'-mmacosx-version-min=26.0','-w','-o',d+'/t',d+'/t.c'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr)
            r=subprocess.run([d+'/t'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout)
    def test_auto(self):
        body=Path('rootprobe/darwin27/speed_auto.h').read_text()
        c='''#include <stdbool.h>
#include <stdio.h>
'''+body+'''
static struct blade_speed_auto s;static int go(int n,unsigned b,unsigned d,bool c){int r=0;while(n--)r=blade_speed_step(&s,b,d,c,0);return r;}
static int mv(int n,unsigned b,unsigned d,bool c,unsigned p){int r=0;while(n--)r=blade_speed_step(&s,b,d,c,p);return r;}
#define IS(x,y) if((x)!=(y)){printf("line %d\\n",__LINE__);return 1;}
int main(void){IS(go(100,1,50,1),33128)IS(go(15,3,50,1),33128)IS(go(1,3,50,1),38128)IS(go(400,6,84,1),38128)
IS(go(31,1,60,1),38128)IS(go(1,1,60,1),33128)                   /* 8 s calm */
IS(go(16,8,60,1),38128)IS(go(3,8,97,1),38128)                   /* a short peak is allowed */
IS(go(60,8,95,1),33128)IS(go(200,8,80,1),33128)IS(go(200,8,72,1),38128)      /* long heat, still hot, cooled down */
IS(go(1,8,60,0),33128)IS(go(100,8,60,0),33128)IS(go(100,8,0,1),33128)      /* battery; heat not known */
s=(struct blade_speed_auto){0};for(int i=0;i<200;i++)IS(blade_speed_step(&s,i%3?0:4,50,1,0),33128)      /* short work */
s=(struct blade_speed_auto){0};IS(go(16,4,64,1),38128)for(int i=0;i<200;i++)IS(blade_speed_step(&s,4,i%4?80:90,1,0),38128)      /* no going up and down */
s=(struct blade_speed_auto){0};IS(mv(1,2,50,1,14),33128)IS(mv(1,2,50,1,14),43128)IS(mv(8,2,50,1,14),43128)IS(mv(5,1,50,1,14),43128)IS(mv(1,1,50,1,14),33128)      /* a drag; 1.5 s with one processor */
s=(struct blade_speed_auto){0};mv(2,2,50,1,14);for(int i=0;i<60;i++)IS(blade_speed_step(&s,i%3?1:2,50,1,16),43128)IS(mv(2,0,50,1,0),33128)      /* looks that miss one; still */
s=(struct blade_speed_auto){0};IS(mv(1,2,50,1,14),33128)IS(mv(1,1,50,1,14),33128)IS(mv(1,2,50,1,14),43128)      /* one missed at the beginning */
s=(struct blade_speed_auto){0};for(int i=0;i<200;i++)IS(blade_speed_step(&s,i%5?1:2,50,1,15),33128)      /* a film with a second processor now and then */
s=(struct blade_speed_auto){0};IS(mv(40,1,50,1,15),33128)IS(mv(40,3,50,1,2),38128)      /* a film: one processor; work without movement */
s=(struct blade_speed_auto){0};IS(mv(81,2,60,1,30),43128)IS(mv(1,2,60,1,30),38128)IS(mv(400,2,60,1,30),38128)      /* a game: 20 s, then the usual fast */
IS(mv(4,2,60,1,0),38128)IS(mv(2,2,60,1,30),43128)      /* stood still for a second: again */
s=(struct blade_speed_auto){0};IS(mv(100,3,60,0,30),33128)IS(mv(100,3,95,1,30),33128)      /* battery; hot */
return 0;}'''
        with tempfile.TemporaryDirectory() as d:
            Path(d,'t.c').write_text(c);sdk=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'
            r=subprocess.run(['mac-clang','-isysroot',str(sdk),'-mmacosx-version-min=26.0','-w','-o',d+'/t',d+'/t.c'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr)
            r=subprocess.run([d+'/t'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout)
if __name__=='__main__':unittest.main()

import calendar,re,subprocess,tempfile,unittest
from pathlib import Path

SOURCE='''#include <stdio.h>
#include "cmos_time.h"
int main(void){unsigned v[7];
 while(scanf("%x %x %x %x %x %x %x",v,v+1,v+2,v+3,v+4,v+5,v+6)==7){
  unsigned char r[7];for(int i=0;i<7;i++)r[i]=(unsigned char)v[i];
  printf("%llu\\n",blade_cmos_seconds(r));}}
'''

class Clock(unittest.TestCase):
    def test_conversion(self):
        bcd=lambda n:n//10<<4|n%10
        cases=[]
        for y,m,d in ((0,1,1),(0,2,29),(0,3,1),(23,12,31),(24,2,29),(24,3,1),(26,12,19),(99,12,31)):
            for h,mi,s in ((0,0,0),(11,59,59),(12,0,0),(23,59,59)):
                want=calendar.timegm((2000+y,m,d,h,mi,s))
                half=h%12 or 12
                cases+=[([s,mi,h,d,m,y,6],want),([bcd(x) for x in (s,mi,h,d,m,y)]+[2],want),
                        ([bcd(s),bcd(mi),bcd(half)|(0x80 if h>11 else 0),bcd(d),bcd(m),bcd(y),0],want),
                        ([s,mi,half|(0x80 if h>11 else 0),d,m,y,4],want)]
        for bad in ([60,0,0,1,1,26,6],[0,0,24,1,1,26,6],[0,0,0,0,1,26,6],[0,0,0,1,13,26,6],[0x1f,0,0,1,1,0x26,2],[255]*7):
            cases.append((bad,0))
        with tempfile.TemporaryDirectory(dir='build') as folder:
            p=Path(folder)
            (p/'t.c').write_text(SOURCE)
            subprocess.run(['clang','-Wall','-Wextra','-Werror','-fsanitize=undefined','-Irootprobe',p/'t.c','-o',p/'t'],check=True)
            out=subprocess.check_output([(p/'t').resolve()],text=True,input='\n'.join(' '.join(f'{x:x}' for x in c) for c,_ in cases))
        self.assertEqual([int(x) for x in out.split()],[w for _,w in cases])

    def test_cmos_data_is_never_written(self):
        source=Path('rootprobe/blade_clock.inc').read_text()
        self.assertEqual(re.findall(r'out[bwl][^"]*',source),['outb %0, $0x70'])
        self.assertNotIn("'AppleRTC'",Path('tools/drivers.py').read_text())

if __name__=='__main__':
    unittest.main()

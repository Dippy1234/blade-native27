"""Our H.264 parser (video/h264.h): real clip headers when there, and broken streams must never read outside the data."""
import subprocess,tempfile,unittest
from pathlib import Path
CC=str(Path.home()/'xnu86-kit/gpu-build/bin/mac-clang')
SRC=r'''
#include <stdio.h>
#include <stdlib.h>
#include "h264.h"
static struct h264 h;
int main(int c,char**v){
 struct bits b={(const uint8_t*)"\xa6\x42\x98\xe2\x04\x8a",6};unsigned w[]={0,1,2,3,4,5,6,7,8,9};for(int i=0;i<9;i++)if(bits_ue(&b)!=w[i])return 1;   /* 1 010 011 00100 ... */
 struct bits e={(const uint8_t*)"\x00\x00\x03\x01",4};if(bits_n(&e,24)!=1||e.bad)return 2;
 bits_1(&e);if(!e.bad)return 3;
 FILE*f=fopen(v[1],"rb");static uint8_t d[1<<20];size_t have=f?fread(d,1,sizeof d,f):0;srand(5);
 for(int round=0;round<200000;round++){                    /* each NAL in a block of its exact size: the checker sees every byte too many */
  size_t n=1+rand()%60;uint8_t*p=malloc(n);for(size_t i=0;i<n;i++)p[i]=rand();
  if(have>1000&&round%2){size_t a=4+rand()%80;for(size_t i=0;i<n;i++)p[i]=d[a+i];if(rand()%3)p[rand()%n]^=1<<rand()%8;}
  struct h264_slice s;int k=rand()%4;
  if(k==0)h264_sps_read(&h,p,n);else if(k==1)h264_pps_read(&h,p,n);
  else{p[0]=(p[0]&0x60)|(rand()%5?1:5);if(h264_slice_read(&h,p,n,&s)){h264_begin(&h,&s);h264_end(&h,&s,rand()%17);int u=0;for(int i=0;i<17;i++)u+=h.ref[i].used;if(u>16&&u>h264_keeps(&h.sps[h.pps[s.pps].s.seq_parameter_set_id]))return 4;}}
  free(p);}
 puts("parser passed");return 0;}
'''
class Parser(unittest.TestCase):
    def test_parser(self):
        with tempfile.TemporaryDirectory() as t:
            t=Path(t);(t/'p.c').write_text(SRC)
            r=subprocess.run([CC,'-g','-O1','-fsanitize=undefined','-fsanitize-trap=undefined','-Ivideo','-Ibuild/mesa/src/include','-o',t/'p',t/'p.c'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr[-2000:])
            r=subprocess.run([t/'p','build/clip-640.bin'],capture_output=True,text=True,timeout=60,env={'MallocGuardEdges':'1','MallocScribble':'1','DYLD_INSERT_LIBRARIES':'/usr/lib/libgmalloc.dylib'} if Path('/usr/lib/libgmalloc.dylib').exists() else None)
            self.assertEqual(r.returncode,0,(r.returncode,r.stdout[-500:],r.stderr[-800:]))
if __name__=='__main__':unittest.main()

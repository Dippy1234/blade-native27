"""Our VP9 header reader (video/vp9.h): the clips Safari made, when there, and broken data must never be read outside its block."""
import subprocess,tempfile,unittest
from pathlib import Path
CC=str(Path.home()/'xnu86-kit/gpu-build/bin/mac-clang')
SRC=r'''
#include <stdio.h>
#include <stdlib.h>
#include "vp9.h"
int main(int c,char**v){
 static uint8_t keep[4096];uint32_t kept=0;
 for(int a=1;a<c;a++){FILE*f=fopen(v[a],"rb");if(!f)continue;static struct vp9 s;memset(&s,0,sizeof s);uint32_t n,i=0,shown=0,hidden=0,again=0,prev=0;int slot=0;
  while(fread(&n,4,1,f)==1&&n<9000000){uint8_t*p=malloc(n);if(fread(p,1,n,f)!=n)return 2;if(!kept){kept=n<4096?n:4096;memcpy(keep,p,kept);}
   uint32_t part[8],at=0;int k=vp9_split(p,n,part);if(!k)return 3;
   for(int j=0;j<k;j++){struct vp9_frame q;if(!part[j])continue;if(!vp9_read(&s,p+at,part[j],&q)){printf("%s packet %u part %d refused\n",v[a],i,j);return 4;}at+=part[j];
    again+=q.existing;hidden+=!q.show;shown+=q.show;prev+=q.pic.flags.UsePrevFrameMvs;if(i<2)printf("  %ux%u key %d show %d header %u first %u q %u tiles %u %u filter %u refresh %02x\n",q.width,q.height,q.key,q.show,q.header,q.first,q.pic.base_q_idx,q.pic.tile_cols_log2,q.pic.tile_rows_log2,q.filter.loop_filter_level,q.refresh);
    vp9_done(&s,&q,slot++%9);}
   free(p);i++;}
  fclose(f);printf("%s: %u packets, %u shown, %u hidden, %u again, %u with old vectors\n",v[a],i,shown,hidden,again,prev);if(shown!=i)return 5;}
 srand(7);static struct vp9 s;
 for(int r=0;r<400000;r++){uint32_t n=1+rand()%70;uint8_t*p=malloc(n);for(uint32_t i=0;i<n;i++)p[i]=(uint8_t)rand();if(kept>200&&r%2){uint32_t a=0;for(uint32_t i=0;i<n;i++)p[i]=keep[a+i];p[rand()%n]^=1<<rand()%8;}
  uint32_t part[8];int k=vp9_split(p,n,part);uint32_t sum=0;for(int i=0;i<k;i++)sum+=part[i];if(sum>n)return 6;
  struct vp9_frame q;if(vp9_read(&s,p,n,&q)){if(!q.existing&&(q.header+q.first>=n||!q.width||!q.height))return 7;vp9_done(&s,&q,rand()%9);}free(p);}
 puts("parser passed");return 0;}
'''
class Vp9(unittest.TestCase):
    def test_parser(self):
        with tempfile.TemporaryDirectory() as t:
            t=Path(t);(t/'p.c').write_text(SRC)
            r=subprocess.run([CC,'-g','-O1','-Wall','-fsanitize=undefined','-fsanitize-trap=undefined','-Ivideo','-Ibuild/mesa/src/include','-o',t/'p',t/'p.c'],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr[-2000:])
            r=subprocess.run([t/'p',*sorted(map(str,Path('build/clips-vp9').glob('*.bin')))],capture_output=True,text=True,timeout=60,env={'DYLD_INSERT_LIBRARIES':'/usr/lib/libgmalloc.dylib'})
            self.assertEqual(r.returncode,0,(r.returncode,r.stdout[-900:],r.stderr[-500:]))
            print(r.stdout)
if __name__=='__main__':unittest.main()

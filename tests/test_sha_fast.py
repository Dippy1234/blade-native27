"""The loader checks the kernel file with the processor's SHA instructions (efi/sha_fast.h) or the plain way: the same answer from both."""
import hashlib,os,re,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];TOOLS=Path.home()/'.local/blade-toolchain/bin'
def constants():                                                # from the definition: roots of the first primes
    from decimal import Decimal,getcontext
    getcontext().prec=60;ps=[n for n in range(2,312) if all(n%d for d in range(2,n))]
    part=lambda x:int((x%1)*2**32)
    return [part(Decimal(p)**(Decimal(1)/3)) for p in ps[:64]],[part(Decimal(p).sqrt()) for p in ps[:8]]
MAIN='''
#include <stdio.h>
#include <stdlib.h>
typedef unsigned long long U;typedef unsigned D;typedef unsigned char B;
static U BLADE_SIZE;static D blade_digest[8];
%s
%s
int main(int c,char**v){FILE*f=fopen(v[1],"rb");fseek(f,0,2);BLADE_SIZE=ftell(f);rewind(f);B*p=malloc(BLADE_SIZE);if(fread(p,1,BLADE_SIZE,f)!=BLADE_SIZE)return 2;
for(int i=0;i<8;i++){char n[9]={0};for(int k=0;k<8;k++)n[k]=v[2][8*i+k];blade_digest[i]=strtoul(n,0,16);}
int ok=matches_build(p,BLADE_SIZE),bad=0;U at[]={0,BLADE_SIZE/2,BLADE_SIZE-1};for(int i=0;i<3;i++){p[at[i]]^=1;bad+=matches_build(p,BLADE_SIZE);p[at[i]]^=1;}
printf("%%d %%d %%d\\n",sha_has(),ok,bad);}'''
class ShaFast(unittest.TestCase):
    def test_both_ways(self):
        k,h=constants();words=lambda n,w:f'static const D {n}[{len(w)}]={{'+','.join(f'{x:#x}u' for x in w)+'};\n'
        text=(ROOT/'efi/collection.h').read_text();part=text[text.index('static D rotate'):text.index('// Only the loaded image')]
        with tempfile.TemporaryDirectory() as folder:
            at=Path(folder);said=[];(at/'sha_fast.h').write_text((ROOT/'efi/sha_fast.h').read_text())
            for name,extra in (('fast',''),('plain','#define sha_has() 0\n')):
                part2=part if name=='fast' else part.replace('#include "sha_fast.h"','#define sha_has() 0\n#define sha_fast(a,b,c)')
                (at/f'{name}.c').write_text(MAIN%(words('sha_round',k)+words('sha_initial',h),part2))
                subprocess.run([TOOLS/'clang','-O2','-w','-isysroot',Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk','-target','x86_64-apple-macos26.0',f'-B{TOOLS}',at/f'{name}.c','-o',at/name],check=True)
                for size in (4096,1<<20):
                    data=(at/'data');b=os.urandom(size);data.write_bytes(b)
                    said.append(subprocess.run([at/name,data,hashlib.sha256(b).hexdigest()],capture_output=True,text=True).stdout.split())
        self.assertEqual(said,[['1','1','0']]*2+[['0','1','0']]*2)
if __name__=='__main__':unittest.main()

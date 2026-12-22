"""Takes the Intel slice out of every patched program on this Mac, puts it back with the kernel's view code, and compares with hao's own result.
Read only: the programs are copied to a scratch folder a group at a time. python3 tests/test_translator_view.py [group/groups]"""
import json,os,struct,subprocess,sys,tempfile,zlib
from pathlib import Path
R=Path(__file__).resolve().parent.parent
sys.path[:0]=[str(R/'tools'),str(R/'build/hao-tools/hao/runtime/tools')]
import hao_fat,translator_pack as T
CXX=os.environ.get('CXX',str(Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'))
def without(data):
    """The program as it was before hao: a lone ARM slice as is, else a universal file of the ARM slices."""
    arm=[s for s in hao_fat.slices(data) if s[0]==T.ARM];stub,=[s[2] for s in hao_fat.slices(data) if s[0]==T.X86]
    if len(arm)==1:return arm[0][2],stub
    at=T.ALIGN;head=struct.pack('>II',T.FAT,len(arm));body=b''
    for c,s,b in arm:
        at=(at+T.ALIGN-1)//T.ALIGN*T.ALIGN;head+=struct.pack('>IIIII',c,s,at,len(b),14);body+=bytes(at-T.ALIGN-len(body))+b;at+=len(b)
    return head+bytes(T.ALIGN-len(head))+body,stub
def main():
    k,n=map(int,(sys.argv[1] if len(sys.argv)>1 else '0/1').split('/'))
    names=[x['path'] for x in json.load(open(R/'build/27.3.1/work/embed-26C91/manifest.json'))['files']][k::n]
    skipped=0;items=[]
    with tempfile.TemporaryDirectory(dir=os.environ.get('SCRATCH')) as t:
        t=Path(t);rows=[]
        for i,name in enumerate(names):
            try:data=(Path('/')/name).read_bytes()
            except OSError:skipped+=1;continue
            own,stub=without(data);items.append((name,own,stub))
            (t/f'{i}.own').write_bytes(own);(t/f'{i}.want').write_bytes(hao_fat.combine(own,stub));rows.append(f'{name}\t{t}/{i}.own\t{t}/{i}.want\n')
        p=T.pack(items);(t/'pack').write_bytes(p);(t/'list').write_text(''.join(rows))
        subprocess.run([CXX,'-std=c++17','-O1','-Wall','-Wextra','-Werror',str(R/'tests/translator_view.cpp'),'-o',str(t/'run')],check=True)
        r=subprocess.run([str(t/'run'),str(t/'pack'),str(t/'list')],capture_output=True,text=True)
        print(f'group {k}/{n}:',r.stdout.strip(),f'| not on this macOS or unreadable: {skipped} | pack {len(p)>>10} KB, {len(zlib.compress(p,9))>>10} KB packed');return r.returncode
if __name__=='__main__':sys.exit(main())

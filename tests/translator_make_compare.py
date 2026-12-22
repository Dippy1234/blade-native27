"""translator_make_compare.py MAKER EMBED SYSTEM: makes the slice of every program hao-embed made one for and compares what macOS reads from them."""
import collections,json,os,struct,subprocess,sys,tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
maker,embed,system=sys.argv[1],Path(sys.argv[2]),Path(sys.argv[3]);CR='System/Volumes/Preboot/Cryptexes/'
cr=Path(os.environ.get('BLADE_TRANSLATOR_CRYPTEXES','/'+CR))
def commands(b):
    at=32
    for _ in range(struct.unpack_from('<I',b,16)[0]):
        c,l=struct.unpack_from('<II',b,at);yield c,b[at:at+l];at+=l
def text(r,f=8):o,=struct.unpack_from('<I',r,f);return r[o:].split(b'\0')[0].decode()
def der(b):
    def head(i):
        l=b[i+1];h=2
        if l&0x80:k=l&0x7f;l=int.from_bytes(b[i+2:i+2+k],'big');h+=k
        return b[i],i+h,i+h+l
    _,i,_=head(0);_,_,i=head(i);_,i,end=head(i);out={}
    while i<end:_,s,e=head(i);_,ks,ke=head(s);out[b[ks:ke]]=b[ke:e];i=e
    return out
def facts(b):
    f=dict(mh=struct.unpack_from('<I',b,24)[0]&0x1220000,libs=[],rpaths=[],carried={})
    for c,r in commands(b):
        if c==0x19:
            seg=r[8:24].rstrip(b'\0').decode()
            if seg=='__PAGEZERO':f['zero']=struct.unpack_from('<Q',r,32)[0]
            for k in range(struct.unpack_from('<I',r,64)[0]):
                q=r[72+80*k:152+80*k];n=q[:16].rstrip(b'\0').decode();z,o=struct.unpack_from('<QI',q,40)
                if n not in('__text','__stubs','__cstring','__unwind_info','__got','__const'):f['carried'][seg,n]=b[o:o+z]
        elif c in(0x32,0x2a):f[hex(c)]=r
        elif c==0x80000028:f['stack']=r[16:24]
        elif c in(0xc,0x80000018):f['libs'].append(text(r))
        elif c==0x8000001c:f['rpaths'].append(text(r))
        elif c==0x1d:s,=struct.unpack_from('<I',r,8)
    n,=struct.unpack_from('>I',b,s+8)
    for i in range(n):
        slot,o=struct.unpack_from('>II',b,s+12+8*i);o+=s;z,=struct.unpack_from('>I',b,o+4);d=b[o:o+z]
        if slot==0:
            fl,ho,io,ns=struct.unpack_from('>4I',d,12);f['flags']=fl;f['name']=d[io:].split(b'\0')[0];f['info']=d[ho-32:ho];f['seal']=d[ho-96:ho-64] if ns>=3 else bytes(32)
        if slot==7:f['entitlements']=der(d[8:])
        if slot in(8,9,10,11):f['limits']=1
    return f
def one(x):
    p=x['path'];src=cr/p[len(CR):] if p.startswith(CR) else system/p
    with tempfile.TemporaryDirectory() as t:
        r=subprocess.run([maker,str(src),t+'/o'],capture_output=True,text=True)
        if r.returncode:return p,['not made: '+(r.stdout.strip() or 'unreadable')]
        a=facts(Path(t+'/o').read_bytes());v=subprocess.run(['codesign','-v','--ignore-resources',t+'/o'],capture_output=True,text=True).stderr if hash(p)%20==0 else ''
    b=facts((embed/x['stub']).read_bytes());bad=[k for k in sorted(set(a)|set(b)) if k not in('libs','rpaths','limits') and a.get(k)!=b.get(k)]
    if 'limits' in b:bad.append('(launch limits left out)')
    if [l for l in b['libs'] if l not in a['libs']]:bad.append('a library is missing')
    if [l for l in a['libs'] if l in b['libs']]!=b['libs']:bad.append('order of libraries')
    if not set(r for r in b['rpaths'] if not r.startswith('/Users/'))<=set(a['rpaths']):bad.append('rpaths')
    return p,bad
with ThreadPoolExecutor(4) as pool:res=list(pool.map(one,json.loads((embed/'manifest.json').read_text())['files']))
c=collections.Counter(b for _,bad in res for b in bad);print('programs',len(res),'the same',sum(not [b for b in bad if b[0]!='('] for _,bad in res))
for k,n in c.most_common():print(f'{n:5} {k:30}',next(p for p,bad in res if k in bad)[-80:])

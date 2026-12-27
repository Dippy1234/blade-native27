"""The translator's lists of Swift values that Intel and ARM code store in different bits, made for the macOS that is running.
hao carries lists of macOS 27.2.1; a row counts for one exact build of a library, so on 27.3.1 none of them did.
  swift_tables.py X86CACHE ARMCACHE OLDFOLDER OUTFOLDER      reads both caches, writes mpenum_gen.inc, archdiff_gen.inc, frozenstruct_gen.inc
Every row comes from the libraries' own layout records (__swift5_mpenum) by the compiler's rules (GenEnum.cpp, as told in hao's Enum.c)."""
import re,struct,sys
from collections import Counter,defaultdict
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from cache_symbols import Cache
MAX=0x7fffffff
KIND={16:'class',17:'struct',18:'enum'}
class Images:
    def __init__(self,path):
        self.c=Cache(Path(path));self.by={n:v for v,n in self.c.images};self.low=min(m[0] for m in self.c.maps);self.arm='arm64' in Path(path).name;self.names={}
    def sections(self,va):
        out={}
        for c,r in self.c.commands(va):
            if c==0x1b:out['uuid']=r[8:24].hex()
            if c==0x19:
                for i in range(struct.unpack_from('<I',r,64)[0]):
                    s=r[72+80*i:152+80*i];out[s[:16].rstrip(b'\0').decode()]=struct.unpack_from('<QQ',s,32)
        return out
    def u32(self,a):return struct.unpack('<I',self.c.read(a,4))[0]
    def rel(self,a):return a+struct.unpack('<i',self.c.read(a,4))[0]
    def pointer(self,a):
        """A pointer as the cache file keeps it: the place from the cache's start in the low bits, the rest is for the loader."""
        v=struct.unpack('<Q',self.c.read(a,8))[0]
        if not v:return None
        v=self.low+(v&((1<<34)-1) if self.arm else v&((1<<40)-1))
        try:self.c.read(v,4);return v
        except KeyError:return None
    def text(self,a):return self.c.read(a,600).split(b'\0')[0].decode(errors='replace')
    def name(self,d,depth=0):
        """The type's full name; None when a part of it cannot be read here."""
        if d in self.names:return self.names[d]
        out=None
        if depth<12:
            kind=self.u32(d)&31;p=struct.unpack('<i',self.c.read(d+4,4))[0];up=None
            if p&1:
                q=self.pointer(d+4+(p&~1));up=self.name(q,depth+1) if q else None      # another library's type
            elif p:up=self.name(d+4+p,depth+1)
            if kind==0:out=self.text(self.rel(d+8))
            elif kind==2:out=up and up+'.(private)'
            elif kind==1:out=up and up+'.(extension)'
            elif kind in KIND or kind==3:out=up and up+'.'+self.text(self.rel(d+8))
        self.names[d]=out;return out
    def types(self,s):
        a,n=s.get('__swift5_types',(0,0))
        for i in range(n//4):
            r=struct.unpack('<i',self.c.read(a+4*i,4))[0]
            if r&3==0:yield a+4*i+r
    def records(self,s):
        a,n=s.get('__swift5_mpenum',(0,0));end=a+n
        while end-a>=8:
            words=self.u32(a+4);uses=words&1;words>>=16
            if not words or a+4+4*words>end:raise ValueError('a layout record is broken')
            at=self.rel(a);b=self.c.read(at,1)[0];d=self.rel(at+1) if b==1 else self.pointer(self.rel(at+1)) if b==2 else None
            if d is not None and self.u32(d)&31==18:
                mask=(0,b'')
                if uses and words>=2:
                    w=self.u32(a+8);n=w&0xffff
                    if n<=4*(words-2):mask=(w>>16,self.c.read(a+12,n))
                yield d,mask
            a+=4+4*words
    def cases(self,d):return self.u32(d+0x14)&0xffffff,self.u32(d+0x18)
def bits(mask):
    o,b=mask;return [8*(o+i)+k for i,x in enumerate(b) for k in range(8) if x>>k&1]
def layout(mask,payload,empty):
    """(tag bits, extra tag bits, extra inhabitants, places of an empty case's number); None: not to be told from the record."""
    spare=bits(mask);s=len(spare);low=8*(mask[0]+len(mask[1]))-s        # at least so many other bits
    if not s:return None
    if empty and low<32 and empty>1<<low:return None
    tags=payload+(1 if empty else 0);need=max(1,(tags-1).bit_length());extra=max(0,need-s)
    room=s+(8*((extra+7)//8) if extra else 0);xi=MAX if room>=31 else min(MAX,(1<<room)-tags)
    other=[i for i in range(8*(mask[0]+len(mask[1]))) if i not in set(spare)][:max(1,(empty-1).bit_length())] if empty else []
    return tuple(spare if extra else spare[-need:]),extra,xi,tuple(other)
def values(mask,payload,empty):
    """Where the unused values are written: the lowest 32 spare bits, turned so that the tag comes last (hao's spare_bit_xi)."""
    s=bits(mask);need=max(1,(payload+(1 if empty else 0)-1).bit_length());rest=len(s)-need
    return s[:32],rest if 0<rest<32 else 0
def row(payload,empty,x,a):
    X,A=layout(x,payload,empty),layout(a,payload,empty)
    if not X or not A:return None
    f=1 if X[0]==A[0] and X[1]==A[1] else 0
    if f and X[3]==A[3]:f|=2
    if values(x,payload,empty)==values(a,payload,empty) and X[1:3]==A[1:3]:f|=4
    o=n=0;mx=ma=b''
    if not f&4:
        o=min(x[0],a[0]);n=max(x[0]+len(x[1]),a[0]+len(a[1]))-o;pad=lambda m:(bytes(m[0]-o)+m[1]).ljust(n,b'\0');mx,ma=pad(x),pad(a)
    return payload,empty,X[2],f,A[2],X[1],A[1],o,n,mx,ma
def make(x86,arm):
    X,A=Images(x86),Images(arm);en=[];diff=[];struct_at=defaultdict(list);note=Counter()
    for path,va in X.by.items():
        s=X.sections(va)
        if '__swift5_types' not in s:continue
        for d in X.types(s):
            if X.u32(d)&31==17:
                n=X.name(d)
                if n:struct_at[n].append((s['uuid'],d-va,path))
        if '__swift5_mpenum' not in s or path not in A.by:continue
        sa=A.sections(A.by[path]);other=defaultdict(list)
        for d,m in A.records(sa):other[A.name(d)].append((d,m))
        mine=defaultdict(list)
        for d,m in X.records(s):mine[X.name(d)].append((d,m))
        for n,l in mine.items():
            o=other.get(n,[])
            if n is None or len(o)!=len(l):note['not paired']+=len(l);continue
            for (d,m),(e,k) in zip(l,o):                                 # private types of the same name: in the order of the file
                if X.cases(d)!=A.cases(e):diff.append((s['uuid'],d-va,'s',n));note['other cases']+=1;continue
                if not bits(m) and not bits(k):note['no spare bits']+=1;continue
                if not bits(m) or not bits(k):diff.append((s['uuid'],d-va,'p',n));continue
                r=row(*X.cases(d),m,k)
                if r:en.append((s['uuid'],d-va,r,n))
                else:note['not told by the record']+=1
    return sorted(en,key=lambda r:r[:2]),sorted(diff),struct_at,note
def old_rows(folder):
    t=(Path(folder)/'mpenum_gen.inc').read_text();out=[]
    for m in re.finditer(r'^\s*\{"([0-9a-f]{32})", (0x[0-9a-f]+), (.*?), "((?:\\x..)*)", "((?:\\x..)*)"\}, /\* (.*?) \*/',t,re.M):
        by=lambda q:bytes(int(v,16) for v in re.findall(r'\\x(..)',q))
        out.append((m[1],int(m[2],16),tuple(int(v,0) for v in m[3].split(', '))+(by(m[4]),by(m[5])),m[6]))
    return out
def compare(old,new):
    a,b=defaultdict(Counter),defaultdict(Counter)
    for r in old:a[r[3]][r[2]]+=1
    for r in new:b[r[3]][r[2]]+=1
    both=[n for n in a if n in b];same=[n for n in both if set(a[n])&set(b[n])];return both,same,[n for n in both if n not in same],[n for n in a if n not in b],[n for n in b if n not in a],a,b
if __name__=='__main__':
    x,a,oldf,outf=sys.argv[1:5];en,diff,structs,note=make(x,a);old=old_rows(oldf)
    both,same,other,gone,fresh,A,B=compare(old,en)
    print(f'enums: {len(en)} rows now, {len(old)} in the old list; types in both {len(both)}, equal {len(same)}, different {len(other)}, only old {len(gone)}, new {len(fresh)}');print(dict(note))
    for n in other[:12]:print('  DIFFERENT',n,[r[:9] for r in A[n]],[r[:9] for r in B[n]])
    print('  only old:',gone[:12]);print('  apart by processor:',Counter(d[2] for d in diff))
    out=Path(outf);out.mkdir(parents=True,exist_ok=True)
    def write(name,rows,key=lambda l:(re.search(r'"([0-9a-f]{32})"',l)[1],int(re.search(r'0x[0-9a-f]+',l)[0],16))):
        """The old rows stay (another build of macOS), ours are put between them: sorted by library and place."""
        lines=(Path(oldf)/name).read_text().splitlines();at=[i for i,l in enumerate(lines) if l.startswith('    {"')]
        assert at==list(range(at[0],at[-1]+1));had={key(l) for l in lines[at[0]:at[-1]+1]};fresh=[r for r in dict.fromkeys(rows) if key(r) not in had]
        body=sorted(lines[at[0]:at[-1]+1]+fresh,key=key);assert len({key(l) for l in body})==len(body)
        (out/name).write_text('\n'.join(lines[:at[0]]+[f'/* And {len(fresh)} rows for the macOS of {Path(x).parts[-1]} it was made on, by tools/swift_tables.py of Blade Native 27. */']+body+lines[at[-1]+1:])+'\n');print(name,len(at),'+',len(fresh))
    q=lambda b:''.join(f'\\x{v:02x}' for v in b)
    write('mpenum_gen.inc',[f'    {{"{u}", {d:#x}, {r[0]}, {r[1]}, {r[2]:#x}, {r[3]}, {r[4]:#x}, {r[5]}, {r[6]}, {r[7]}, {r[8]}, "{q(r[9])}", "{q(r[10])}"}}, /* {n} */' for u,d,r,n in en])
    # types apart by processor: what the records show, and the old list's types by name
    X=Images(x);place=defaultdict(list)
    for path,va in X.by.items():
        s=X.sections(va)
        if '__swift5_types' in s:
            for d in X.types(s):place[X.name(d)].append((s['uuid'],d-va))
    apart=[(u,d,k,n) for u,d,k,n in diff];known={(u,d) for u,d,_,_ in apart}
    for m in re.finditer(r"0x[0-9a-f]+, '(.)'\}, /\* (.*?) \*/",(Path(oldf)/'archdiff_gen.inc').read_text()):
        apart+=[(u,d,m[1],m[2]) for u,d in place.get(m[2],[]) if (u,d) not in known]
    write('archdiff_gen.inc',[f"    {{\"{u}\", {d:#x}, '{k}'}}, /* {n} */" for u,d,k,n in apart])
    frozen=re.findall(r'0x[0-9a-f]+, "(.*?)"\}',(Path(oldf)/'frozenstruct_gen.inc').read_text());miss=[n for n in frozen if n not in structs]
    write('frozenstruct_gen.inc',[f'    {{"{u}", {d:#x}, "{n}"}},' for n in dict.fromkeys(frozen) for u,d,_ in structs.get(n,[])]);print('  frozen structs not found:',len(miss),miss[:8])
    # the two functions of the App Store's library whose result is converted: only the library's number changes
    t=(Path(oldf)/'swiftcall_gen.inc').read_text();u=X.sections(next(v for n,v in X.by.items() if n.endswith('/AppStoreKit') and 'iOSSupport' not in n))['uuid']
    rows=re.findall(r'^    \{"\$s11AppStoreKit.*$',t,re.M);assert len(rows)==2
    print('  App Store library',u,'(its two function rows need the functions to be there: checked by the caller)')
    values=re.findall(r'^    \{(\d+), "(.*)$',t,re.M);first=len(values);assert [int(v[0]) for v in values]==[0,0,1,1]      # each row's values carry the row's number
    calls=[re.sub(r', (\d+), (\d+)\},$',lambda m:f', {int(m[1])+first}, {m[2]}}},',r.replace(re.search(r'"([0-9a-f]{32})"',r)[1],u)) for r in rows]
    last=[l for l in t.splitlines() if re.match(r'    \{\d+, "',l)]
    t=t.replace(rows[-1],'\n'.join([rows[-1]]+calls)).replace('\n'.join(last),'\n'.join(last+[f'    {{{int(n)+2}, "{rest}' for n,rest in values]));(out/'swiftcall_gen.inc').write_text(t)

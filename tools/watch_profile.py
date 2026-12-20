#!/usr/bin/env python3
"""Names the WindowServer samples (blade-watch=1: wR running, wW waiting) of a boot log: watch_profile.py LOG BUILD_FOLDER [FIRST_WINDOW LAST_WINDOW]. Reads only."""
import bisect,collections,struct,subprocess,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
from cache_symbols import Cache
log,folder=sys.argv[1],Path(sys.argv[2]);lo,hi=(int(x) for x in sys.argv[3:5]) if len(sys.argv)>4 else (0,99)
window=-1;rows=[];ticks=0
for l in open(log,errors='replace'):
    if l.startswith('blade-watch window'):window=int(l.split()[2])
    elif l[:3] in ('wR ','wW ') and lo<=window<=hi:
        p=l.split()
        try:rows.append((p[0],int(p[1]),int(p[2],16),[int(x,16) for x in p[3:]]))
        except ValueError:pass
cache=Cache();everything=collections.Counter(a for r in rows for a in r[3][1:])
# The shared cache's slide: the calls that wait are known system calls.
tops=collections.Counter(r[3][0] for r in rows if r[0]=='wW')
want=('_mach_msg2_trap','___psynch_cvwait','___ulock_wait','_semaphore_wait_trap','_semaphore_timedwait_trap','_iokit_user_client_trap')
kernel=[v for v,n in cache.images if n.endswith('/libsystem_kernel.dylib')][0]
stubs={}
for v,at in cache.symbols(kernel):
    n=cache.read(at,60).split(b'\0')[0].decode(errors='replace')
    if n in want:stubs[v]=n
guess=collections.Counter()
for a,n in tops.items():
    for v in stubs:
        for back in (10,12):
            s=a-v-back
            if 0<=s<1<<33 and not s&0xfff:guess[s]+=1
slide=guess.most_common(1)[0][0];print('cache slide',hex(slide),guess.most_common(3)[:2])
first,last=cache.text[0][0],max(t[1] for t in cache.text)
# Our own libraries: the base where most return addresses follow a call instruction.
mods=[]
other=[a for a in everything if not first<=a-slide<last]
for path in (folder/'BladeMetal',folder/'libvulkan_intel.dylib',Path('private/metal/libxnu_m2v.dylib'),Path('private/metal/libvulkan.1.dylib')):
    raw=path.read_bytes();n=struct.unpack_from('<I',raw,16)[0];at=32;size=0;code=None
    for _ in range(n):
        c,l=struct.unpack_from('<II',raw,at)
        if c==0x19 and raw[at+8:at+14]==b'__TEXT':size,off=struct.unpack_from('<QQ',raw,at+32)
        at+=l
    syms=[]
    for s in subprocess.run(['llvm-nm','--demangle','-n',path],capture_output=True,text=True).stdout.splitlines():
        p=s.split(' ',2)
        if len(p)==3 and p[0] and p[1] in 'tT':syms.append((int(p[0],16),p[2]))
    def call(o):return raw[o-5]==0xe8 or raw[o-2]==0xff or raw[o-3]==0xff or raw[o-6]==0xff or raw[o-4]==0xff
    best=(0,0)
    pages=sorted({a&~0xfff for a in other});sample=[a for a,_ in everything.most_common() if a in set(other)][:1500]
    votes=collections.Counter()
    calls=collections.defaultdict(set)
    for o in range(4096,min(size,len(raw))):
        if raw[o-5]==0xe8 and 0<=o+struct.unpack_from('<i',raw,o-4)[0]<size:calls[o&0xfff].add(o>>12)
    for a in sample:
        for p in calls[a&0xfff]:votes[(a>>12)-p]+=everything[a]>0
    base,score=votes.most_common(1)[0] if votes else (0,0);second=votes.most_common(2)[1][1] if len(votes)>1 else 0
    print(path.name,hex(base<<12),score,'next best',second)
    if score>max(4,2*second):mods.append((base<<12,(base<<12)+size,path.name,syms))
def name(a):
    if first<=a-slide<last:
        n=cache.name(a-slide);return n.rsplit('+',1)[0]
    for b,e,n,syms in mods:
        if b<=a<e:
            j=bisect.bisect(syms,(a-b,'\x7f'))-1
            return n.split('.')[0]+' '+(syms[j][1][:130] if j>=0 else '?')
    return 'unknown '+hex(a>>20)
memo={}
def nm(a):
    if a not in memo:memo[a]=name(a)
    return memo[a]
threads=collections.defaultdict(list)
for k,t,kr,f in rows:threads[t].append((k,kr,f))
print('samples',len(rows))
for t,s in sorted(threads.items(),key=lambda x:-sum(y[0]=='wR' for y in x[1]))[:9]:
    run=[x for x in s if x[0]=='wR'];wait=[x for x in s if x[0]=='wW']
    print(f'\n== thread {t}: running {len(run)} (in the kernel {sum(1 for x in run if x[1])}), waiting {len(wait)}')
    for label,part in (('RUN',run),('WAIT',wait)):
        if not part:continue
        inc=collections.Counter();top=collections.Counter()
        for _,_,f in part:
            names=[nm(a) for a in f];top[names[0]]+=1
            for n in set(names):inc[n]+=1
        print(f' {label} top:',*(f'\n   {c/len(part):5.0%} {n[:150]}' for n,c in top.most_common(8)))
        print(f' {label} inside:',*(f'\n   {c/len(part):5.0%} {n[:150]}' for n,c in inc.most_common(34)))

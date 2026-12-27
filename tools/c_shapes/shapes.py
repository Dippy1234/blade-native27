"""Shape (ARM encoding, sizes) of every public C function: small ObjC++ programs that print them, compiled for ARM and run by the translator. shapes.py MACOS OUT [DONE]"""
import subprocess,sys,re,os,collections
from concurrent.futures import ThreadPoolExecutor
sdk=os.environ['SDK'];os.makedirs('sh',exist_ok=True)
done={l.split()[0] for l in open(sys.argv[3])} if len(sys.argv)>3 else set()
where={}
for f in open('fw.txt').read().split()+['UNIX']:
    for l in open(f'names/{f}.txt'):
        n=l.split('\t')[0].strip()
        if n and not n.startswith('__builtin') and n not in where:where[n]=f
by=collections.defaultdict(list)
for n,f in where.items():
    if n not in done:by[f].append(n)
HEAD='''#include <stdio.h>
%s
template<class T,bool V=__is_void(T)> struct Z{static constexpr unsigned s=sizeof(T),a=alignof(T);};template<class T> struct Z<T,true>{static constexpr unsigned s=0,a=0;};
template<class T> void one(){printf("|%%s;%%u;%%u;%%d",@encode(T),Z<T>::s,Z<T>::a,(int)(__is_class(T)||__is_union(T)));}
template<class F> struct S;
template<class R,class...A> struct S<R(*)(A...)>{static void p(const char*n){printf("%%s 0",n);one<R>();(one<A>(),...);puts("");}};
template<class R,class...A> struct S<R(*)(A...,...)>{static void p(const char*n){printf("%%s 1",n);one<R>();(one<A>(),...);puts("");}};
template<class R,class...A> struct S<R(*)(A...) noexcept>:S<R(*)(A...)>{};
template<class R,class...A> struct S<R(*)(A...,...) noexcept>:S<R(*)(A...,...)>{};
int main(){
'''
UNIX=open('unix.txt').read()
def INC(f):return UNIX if f=='UNIX' else f'#import <{f}/{f}.h>'
def do(job):
    f,k,names=job;lost=[]
    for turn in range(6):
        src=f'sh/{f}-{k}.mm';lines=[f'S<decltype(&{n})>::p("{n}");' for n in names]
        open(src,'w').write(HEAD%INC(f)+'\n'.join(lines)+'\n}\n');base=(HEAD%INC(f)).count('\n')+1
        r=subprocess.run(['clang','-target',''+'arm64-apple-macos'+sys.argv[1]+'','-isysroot',sdk,'-std=gnu++17','-fblocks','-w','-O0','-ferror-limit=0','-fno-color-diagnostics','-o',src[:-3],src,'-lobjc','-lc++'],capture_output=True,text=True)
        if r.returncode==0:
            q=subprocess.run(['./'+src[:-3]],capture_output=True,text=True,timeout=60);return q.stdout,lost
        bad={int(x)-base for x in re.findall(rf'{re.escape(src)}:(\d+):\d+: (?:fatal )?error',r.stderr)};bad={b for b in bad if 0<=b<len(names)}
        if not bad:return '',[(f,'ALL',r.stderr[:300],len(names))]
        lost+=[names[b] for b in bad];names=[n for i,n in enumerate(names) if i not in bad]
        if not names:return '',lost
    return '',lost+names
jobs=[(f,i,ns[i:i+900]) for f,ns in by.items() for i in range(0,len(ns),900)]
jobs.sort(key=lambda j:-len(j[2]))
with ThreadPoolExecutor(7) as p:res=list(p.map(do,jobs))
open(sys.argv[2],'w').write(''.join(o for o,_ in res));L=[x for _,l in res for x in l]
open(sys.argv[2]+'.lost','w').write('\n'.join(map(str,L)));print(len(where),'names',sum(o.count('\n') for o,_ in res),'shapes',len(L),'lost');print([x for x in L if isinstance(x,tuple)][:6]);print([x for x in L if not isinstance(x,tuple)][:30])

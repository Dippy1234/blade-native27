#!/usr/bin/env python3.12
"""Which public C functions the translator's simple calling route gets wrong, for its lists (hao/tables).
Upstream's lists hold the functions that Apple's own ARM programs use; an app from elsewhere may use any function of the SDK.
  python3.12 tools/c_tables.py SHAPES UPSTREAM-GEN-FOLDER OUT-FOLDER      SHAPES: build/ctables/shapes.txt (build/ctables/shapes.py)
The simple route (bridge_x86_64.S): x0-x5 -> rdi..r9, x6 x7 -> first two stack slots, the caller's stack slots after them, v0-v7 -> xmm0-7; result x0,x1 / v0,v1."""
import re,sys,os

SIZE={'c':1,'C':1,'B':1,'s':2,'S':2,'i':4,'I':4,'l':4,'L':4,'q':8,'Q':8,'f':4,'d':8,'D':8,'*':8,'@':8,'#':8,':':8,'?':8,'t':16,'T':16}
class Odd(Exception):pass
def parse(s,i=0):
    """one type -> (kind, size, align, leaves [(offset, letter)], next index); kind 's' for an aggregate"""
    while s[i:i+1] and s[i] in 'rnNoORVA':i+=1
    c=s[i:i+1]
    if not c:raise Odd('empty')
    if c=='^':
        j=i+1
        while s[j:j+1] and s[j] in 'rnNoORVA':j+=1
        if not s[j:j+1] or s[j] in ']})':return 'i',8,8,[(0,'^')],j                  # to a vector: clang writes nothing
        if s[j:j+1] in ('?','v'):return 'i',8,8,[(0,'^')],j+1
        return 'i',8,8,[(0,'^')],skip(s,i+1)
    if c=='@':
        if s[i+1:i+2]=='?':
            i+=1
            if s[i+1:i+2]=='<':i=s.index('>',i)-0
        elif s[i+1:i+2]=='"':i=s.index('"',i+2)
        return 'i',8,8,[(0,'^')],i+1
    if c in 'tT':raise Odd('int128')
    if c in SIZE:return ('f' if c in 'fdD' else 'i'),SIZE[c],SIZE[c],[(0,c)],i+1
    if c=='v':return 'v',0,1,[],i+1
    if c=='[':
        m=re.match(r'\[(\d+)',s[i:]);n=int(m[1]);k,z,a,l,j=parse(s,i+m.end())
        if s[j]!=']':raise Odd('array')
        return 's',z*n,a,[(z*q+o,t) for q in range(n) for o,t in l],j+1
    if c in '{(':
        end='}' if c=='{' else ')';j=i+1
        while s[j] not in '='+end:j+=1
        if s[j]==end:raise Odd('no contents')
        j+=1;off=0;al=1;leaves=[];big=0;bits=None
        if s[j]==end:raise Odd('empty aggregate')
        while s[j]!=end:
            if s[j]=='"':j=s.index('"',j+1)+1
            if s[j]=='b':                                         # unsigned int's, as the translator assumes; main() compares the size with the compiler's
                m=re.match(r'b(\d+)',s[j:]);w=int(m[1]);j+=m.end();bits=off*8 if bits is None else bits
                if c=='(' or w>32 or not w:raise Odd('bitfield')
                if bits//32!=(bits+w-1)//32:bits=(bits+31)//32*32
                leaves+=[(o,'C') for o in range(bits//8,(bits+w+7)//8)];bits+=w;off=(bits+7)//8;big=max(big,off);al=max(al,4);continue
            bits=None
            k,z,a,l,j=parse(s,j);al=max(al,a)
            at=0 if c=='(' else (off+a-1)//a*a
            leaves+=[(at+o,t) for o,t in l];off=at+z;big=max(big,off)
        return 's',(big+al-1)//al*al,al,leaves,j+1
    raise Odd('letter '+c)
def skip(s,i):
    """end of the type at i, whatever is in it"""
    while s[i:i+1] and s[i] in 'rnNoORVA^':i+=1
    c=s[i:i+1]
    if c=='j':return i+2
    if c and c in '{([':
        e={'{':'}','(':')','[':']'}[c];d=0
        while True:
            if s[i]==c:d+=1
            elif s[i]==e:
                d-=1
                if not d:return i+1
            i+=1
    if c=='@' and s[i+1:i+2]=='?':return i+2
    return i+1

def hfa(l,z):
    l=sorted(set(l));t={x for _,x in l}                             # a union's members lie on each other
    return len(l)<=4 and len(t)==1 and t<=set('fdD') and len({o for o,_ in l})==len(l) and next(iter(t))
def arm(ret,args):
    """where each 8-byte piece of the arguments is: register or packed stack offset; and the result"""
    x=v=sp=0;P=[]
    for n,(k,z,a,l) in enumerate(args):
        if k=='s':
            h=hfa(l,z)
            if h:
                m=len(set(l))
                if v+m<=8:P+=[(n,o,('v',v+q)) for q,(o,_) in enumerate(sorted(set(l)))];v+=m
                else:
                    v=8;sp=(sp+a-1)//a*a;P+=[(n,o,('stk',sp+o)) for o in range(0,z,8)];sp+=z
            elif z>16:P.append((n,0,('ref',)));x+=1
            else:
                w=(z+7)//8
                if x+w<=8:P+=[(n,8*q,('x',x+q)) for q in range(w)];x+=w
                else:x=8;sp=(sp+7)//8*8;P+=[(n,8*q,('stk',sp+8*q)) for q in range(w)];sp+=8*w
        elif k=='f':
            if v<8:P.append((n,0,('v',v)));v+=1
            else:sp=(sp+z-1)//z*z;P.append((n,0,('stk',sp)));sp+=z
        else:
            if x<8:P.append((n,0,('x',x)));x+=1
            else:sp=(sp+z-1)//z*z;P.append((n,0,('stk',sp)));sp+=z
    k,z,a,l=ret;R=[]
    if k=='s':
        if hfa(l,z):R=[(o,('v',q)) for q,(o,_) in enumerate(sorted(set(l)))]
        elif z>16:R=['mem']
        else:R=[(8*q,('x',q)) for q in range((z+7)//8)]
    return P,R
def classes(z,l):
    if z>16 or any(t=='D' for _,t in l):return None
    c=['v']*((z+7)//8)
    for o,t in l:
        if t not in 'fd':c[o//8]='x'
    return c
def intel(ret,args):
    """the same for SysV, in the simple route's terms: rdi.. = x0-5, stack slot 0,1 = x6,x7, slot k = caller's stack 8*(k-2)"""
    k,z,a,l=ret;R=[];x=v=slot=0;P=[]
    if k=='s':
        c=classes(z,l)
        if c is None:R=['mem']
        else:
            n={'x':0,'v':0}
            for q,t in enumerate(c):R.append((8*q,(t,n[t])));n[t]+=1
    if R==['mem']:raise Odd('result in memory')
    def stack():
        nonlocal slot
        s=slot;slot+=1;return ('x',6+s) if s<2 else ('stk',8*(s-2))
    for n,(k,z,a,l) in enumerate(args):
        if k=='s':
            c=classes(z,l)
            if c and x+c.count('x')<=6 and v+c.count('v')<=8:
                for q,t in enumerate(c):
                    if t=='x':P.append((n,8*q,('x',x)));x+=1
                    else:P.append((n,8*q,('v',v)));v+=1
            else:P+=[(n,8*q,stack()) for q in range((z+7)//8)]
        elif k=='f':
            if v<8:P.append((n,0,('v',v)));v+=1
            else:P.append((n,0,stack()))
        else:
            if x<6:P.append((n,0,('x',x)));x+=1
            else:P.append((n,0,stack()))
    return P,R

def look(enc):
    """'' the simple route is right; 'agg' an aggregate goes wrong; 'stack' stack arguments do; else why it is not known"""
    T=[]
    try:
        for e,z,a in enc:
            k,zz,aa,l,j=parse(e)
            if j!=len(e):raise Odd('rest '+e[j:])
            if k!='v' and zz!=z:raise Odd(f'size {zz} for {z}')
            T.append((k,z,a,l))                                     # the compiler's alignment: #pragma pack, vectors in a union
    except Odd as o:return '?'+str(o)
    s=any(t[0]=='s' for t in T)
    if any(t=='D' for k in T for _,t in k[3]):return 'ld'
    try:same=arm(T[0],T[1:])==intel(T[0],T[1:])
    except Odd:same=False
    return '' if same else 'agg' if s else 'stack'

def plain(e):
    e=re.sub(r'\^(?=[\]})]|$)','^v',e)
    return re.sub(r'(?<![A-Za-z0-9_])r(?=[\^*@])','',e)
def rows(p):
    t=open(p).read();return t,dict(re.findall(r'^\s*\{"(_[^"]+)", *("[^"]*"|\'.\')',t,re.M))
def main():
    shapes,gen,out=sys.argv[1:4];S={};shape={}
    for l in open(shapes):
        n,va=l.split('|')[0].split();f=[x.split(';') for x in l.rstrip('\n').split('|')[1:]]
        S['_'+n]=(int(va),[(e,int(z),int(a)) for e,z,a,_ in f]);shape['_'+n]=[(*x[:3],int(x[3])) for x in f]
    have={t:rows(f'{gen}/{t}_gen.inc') for t in('sigdb','stackargs','narrowret','vecfn','aggspi','varargs','intvarargs')}
    known=set().union(*[set(re.findall(r'\{"(_[^"]+)"',t)) for t,_ in have.values()])
    for f in('interpose','libm','bridge','callbacks','valist_builder'):                       # those the code itself names
        q=f'{gen}/../bridge/abi/{f}.c'
        if os.path.exists(q):known|=set(re.findall(r'"(_[A-Za-z0-9_$]+)"',open(q).read()))
    new={'sigdb':{},'stackargs':{},'narrowret':{}};why={};wrong=[];odd={}
    for n,(va,enc) in S.items():
        k=look(enc)
        if n in have['sigdb'][1] or n in have['stackargs'][1]:
            if k=='':wrong.append(n)
            continue
        if n in known:continue
        if va or k[:1]=='?' or k=='ld':why.setdefault('variadic, result or argument an aggregate' if va and any(x[3] for x in shape[n]) else 'variadic' if va else k,[]).append(n);continue
        e=''.join(plain(x[0]) for x in enc)
        if k:new['sigdb' if k=='agg' else 'stackargs'][n]=e
        elif plain(enc[0][0]) in('B','c','C','s','S'):new['narrowret'][n]=plain(enc[0][0])
    for t,a in new.items():
        text,_=have[t];q="'" if t=='narrowret' else '"';lines=text.split('\n');first=next(i for i,l in enumerate(lines) if l.lstrip().startswith('{"'))
        old=[l for l in lines[first:] if l.strip()];assert all(l.lstrip().startswith('{"') for l in old),t
        both=old+[f'    {{"{n}", {q}{e}{q}}},' for n,e in a.items()];both.sort(key=lambda l:re.search(r'"([^"]+)"',l)[1].encode())
        assert len({re.search(r'"([^"]+)"',l)[1] for l in both})==len(both)
        os.makedirs(out,exist_ok=True)
        head='\n'.join(lines[:first]).replace(' * The generator is not part',f' * With {len(a)} rows for public functions of the macOS 26.1 SDK that no program of Apple\'s imports (tools/c_tables.py).\n * The generator of the others is not part')
        open(f'{out}/{t}_gen.inc','w').write(head+'\n'+'\n'.join(both)+'\n')
        print(t,'had',len(old),'new',len(a),list(a.items())[:4])
    # functions with a changing number of arguments: the one that takes a va_list, with the same arguments before it
    text,_=have['varargs'];lines=text.rstrip('\n').split('\n');add=[]
    for n in why.get('variadic',[]):
        for v in('_v'+n[1:],n.replace('printf','vprintf'),n.replace('scanf','vscanf')):
            if v!=n and v in S and not S[v][0] and S[v][1][:-1]==S[n][1] and S[v][1][-1][0]=='*':add.append((n,v[1:],len(S[n][1])-1));break
    add=[x for x in add if x[2]<=8]                                # more: some of them on the stack, before the changing ones
    first=next(i for i,l in enumerate(lines) if l.lstrip().startswith('{"'));both=lines[first:]+[f'    {{"{n}", "{v}", {k}, 0}},' for n,v,k in add]
    assert all(l.lstrip().startswith('{"') for l in lines[first:] if l.strip());both=[l for l in both if l.strip()];both.sort(key=lambda l:re.search(r'"([^"]+)"',l)[1].encode())
    open(f'{out}/varargs_gen.inc','w').write('\n'.join(lines[:first]+both)+'\n');print('varargs new',len(add),add)
    # functions that take a va_list (build/ctables/names: the declarations as written; on ARM it is a plain pointer, so the shape does not tell)
    text=open(f'{gen}/vlist_gen.inc').read();lines=text.rstrip('\n').split('\n');done=set(re.findall(r'\{"(_[^"]+)"',text+open(f'{gen}/../bridge/abi/interpose.c').read()));add={};missing=set()
    for f in os.listdir(os.path.dirname(shapes)+'/names'):
        if not f.endswith('.txt'):continue
        for l in open(os.path.dirname(shapes)+'/names/'+f):
            n,_,ty=l.rstrip('\n').partition('\t');n='_'+n
            if 'va_list' not in ty or n in done or n not in S:continue
            ar=[x.strip() for x in re.split(r',(?![^()]*\))',ty[ty.index('(')+1:ty.rindex(')')])];at=[i for i,x in enumerate(ar) if re.search(r'(^|_| )va_list$',x) and '(' not in x]
            if len(at)==1 and len(ar)==len(S[n][1])-1 and at[0]<8 and all(c.lstrip('rnNoORV')[:1] in '^*@#:?cCsSiIlLqQB' for c,_,_ in S[n][1][1:]):add[n]=at[0]
            else:missing.add((n,ty[:120]))
    first=next(i for i,l in enumerate(lines) if l.lstrip().startswith('{"'));both=lines[first:]+[f'    {{"{n}", {k}}},' for n,k in add.items()]
    both=[l for l in both if l.strip()];assert all(l.lstrip().startswith('{"') for l in both);both.sort(key=lambda l:re.search(r'"([^"]+)"',l)[1].encode())
    open(f'{out}/vlist_gen.inc','w').write('\n'.join(lines[:first]+both)+'\n');print('vlist new',len(add),add);print('va_list not placed:',sorted(missing))
    print('in upstream\'s lists though the simple route is right by this calculation:',len(wrong),wrong[:8])
    print('not decided:',{k:(len(v),v[:60]) for k,v in sorted(why.items(),key=lambda x:-len(x[1]))})
if __name__=='__main__':main()

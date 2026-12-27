"""WindowServer's main thread in a spindump file: which of our graphics driver's calls it is in, or whose work else. spin_share.py FILE"""
import re,sys,collections
rows=[];on=False
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'  Thread (0x[0-9a-f]+)(.*)',l)
    if m:on='com.apple.main-thread' in m[2] or 'ws_main_thread' in m[2];continue
    if l.startswith('  Binary Images'):on=False
    m=re.match(r'( +\*?)(\d+) +(.*)',l) if on else None
    if m:rows.append((len(m[1]),int(m[2]),m[3].strip(),'*' in m[1]))
OUR=re.compile(r'^(-\[Xcm|\+\[Xcm|xm2v_)|\((BladeMetal|libxnu_m2v\.dylib|libvulkan_intel\.dylib) \+')
AP=[('blur and glass',r'backdrop|blur|glass|variable_'),('drawing the layers',r'render_update|OGL|render_layers|MetalContext'),('preparing the layers',r'Updater|prepare_layer|update'),('window lists, shapes and events',r'SkyLight')]
tot=0;call=collections.Counter();inside=collections.Counter();apple=collections.Counter();stage=collections.Counter();own=collections.Counter();st=[]
for i,(d,n,w,k) in enumerate(rows):
    while st and st[-1][0]>=d:st.pop()
    st.append((d,w));kids=0;c=None
    for e,x,_,_ in rows[i+1:]:
        if e<=d:break
        if c is None:c=e
        if e==c:kids+=x
    s=n-kids
    if s<=0 or not w.endswith(('(running)','(runnable)')):continue
    tot+=s;names=[x for _,x in st];f=lambda x:re.sub(r' \+ \d+ \(.*','',x)[:110]
    at=next((j for j,x in enumerate(names) if OUR.search(x)),None)
    if at is None:
        apple[next((t for t,r in AP if any(re.search(r,x,re.I) for x in names)),'the rest')]+=s
        own[next((f(x) for x in reversed(names) if '__kernel__' not in x),'?')]+=s
    else:
        call[f(names[at])]+=s
        for x in {re.sub(r'^_R\w*?metal2vulkan_runtime','m2v:',f(x)) for x in names[at+1:] if OUR.search(x)}:inside[x]+=s
print('main thread, running samples',tot,'| our graphics driver',sum(call.values()),'| Apple\'s own work',sum(apple.values()))
for t,c,n in(('Apple',apple,8),('calls into ours',call,16),('inside ours, with what it calls',inside,34),('Apple, own time',own,16)):
    print('--',t);[print(f'{v:6d} {100*v/tot:4.1f}%  {k}') for k,v in c.most_common(n)]

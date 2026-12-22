"""Who uses WindowServer's main thread, from a `sample` file: by library (own time), and the first function of our driver on the way down."""
import re,sys,collections
t=open(sys.argv[1]).read();g=t[t.index('Call graph'):t.index('Total number')]
for b in re.split(r'\n(?=    \d+ Thread_)',g):
    if 'ws_main_thread' not in b.split('\n')[0]+b[:200]:continue
    rows=[]
    for l in b.splitlines():
        m=re.match(r'([ +!:|]*)(\d+) (.*)',l)
        if m:rows.append((len(m[1]),int(m[2]),re.sub(r'  \[.*','',m[3])))
    own=collections.Counter();ours=collections.Counter();stage=collections.Counter();deep=collections.Counter();stack=[]
    for i,(d,n,name) in enumerate(rows):
        while stack and stack[-1][0]>=d:stack.pop()
        stack.append((d,name));kids=0
        for e,k,_ in rows[i+1:]:
            if e<=d:break
            if e==d+2:kids+=k
        s=n-kids
        if s<=0:continue
        lib=re.search(r'\(in ([^)]*)\)',name);lib=lib[1] if lib else '?'
        wait=bool(re.search(r'mach_msg2_trap|cvwait|semaphore|mutexwait',name))
        own['waiting' if wait else lib]+=s
        names=[x for _,x in stack]
        f=next((x for x in names if 'in BladeMetal' in x),None)
        ours[re.sub(r'\(objc.*|  .*|\(in.*| \+.*','',f) if f else '(not in our driver)']+=s
        r=[x for x in names if 'libxnu_m2v' in x or 'libvulkan_intel' in x]
        if f:deep[re.sub(r'\(objc.*|  .*','',f)+' > '+(re.sub(r'  .*| \+.*','',r[0])[:60] if r else '-')]+=s
        key=next((k for k in('render_update','present_update','prepare_coreanimation','CGXRunOneEventPass','CGXUpdateDisplay','CGXRunOneServicesPass') if any(k in x for x in names)),'other');stage[key]+=s
    for title,c in(('own time by library',own),('stage',stage),('through our driver',ours),('and below it',deep)):
        print('--',title,'of',rows[0][1]);[print('   %3d  %s'%(n,k)) for k,n in c.most_common(16)]

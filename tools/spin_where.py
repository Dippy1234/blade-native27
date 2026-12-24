"""Who uses the processor, from a spindump file (tools/ws_profile.sh): own time by library and by function, only samples that were running."""
import re,sys,collections
text=open(sys.argv[1],errors='replace').read().splitlines()
threads=[];cur=None
for l in text:
    m=re.match(r'  Thread (0x[0-9a-f]+)(.*)',l)
    if m:cur=(m[1]+m[2][:110],[]);threads.append(cur);continue
    if l.startswith('  Binary Images') or l.startswith('  Footprint'):cur=None
    m=re.match(r'( +\*?)(\d+) +(.*)',l) if cur else None
    if m:cur[1].append((len(m[1]),int(m[2]),m[3],'*' in m[1]))
tot=collections.Counter();lib=collections.Counter();fun=collections.Counter();ours=collections.Counter();stage=collections.Counter();kernel=collections.Counter()
for name,rows in threads:
    stack=[];stars=[]
    for i,(d,n,what,k) in enumerate(rows):
        while stack and stack[-1][0]>=d:stack.pop();stars.pop()
        stack.append((d,what));stars.append(k);kids=0;child=None
        for e,c,_,_ in rows[i+1:]:
            if e<=d:break
            if child is None:child=e
            if e==child:kids+=c
        s=n-kids
        if s<=0:continue
        names=[w for _,w in stack];run=what.endswith('(running)') or what.endswith('(runnable)')
        if not run:tot[name,'waits']+=s;continue
        tot[name,'runs']+=s
        user=[w for (_,w),st in zip(stack,stars) if not st] or [what];kern=[w for (_,w),st in zip(stack,stars) if st]
        u=user[-1];L=re.search(r' in ([^() ]+) \+ \d+\)|\(([^()+]*?) \+ \d+\)',u);L=(L[1] or L[2]) if L else '?'
        # 609932 and 507800: where a processor stands that the profiler stopped in a program's own code
        real=bool(kern) and not (len(kern)<=8 and any('+ 609932)' in w or '+ 507800)' in w for w in kern))
        f=re.sub(r' \+ \d+ \(.*','',u)[:130]
        lib[('system call from ' if real else '')+L]+=s;fun[('K ' if real else '')+f+' ['+L+']']+=s
        if real:kernel[' < '.join(re.sub(r'.*\((\S+) \+ (\d+)\).*',r'\1+\2',w) for w in kern[-1:-5:-1])]+=s
        for key in dict.fromkeys(re.sub(r' \+ \d+ \(.*','',w)[:150] for w in names if re.search(r'metal2vulkan|xm2v|\[Xcm|libxnu_m2v|vulkan_intel',w)):ours[key]+=s
        for key,v in {'render_update':'render_update','CoreDisplay/present':'present_update|CoreDisplay','CA commit/server':'render-server|CA::Render::Server','blur/backdrop':r'backdrop|blur|variable_|glass|sdf','shadow':'shadow','lowering replay':'Batch5lower|6replay','encoder new':'render_encoder_new','encoder end':'encoder_end','commit':'command_buffer_commit','draw call':r'xm2v_render_encoder_draw','input/events':'CGXRunOneEventPass|event'}.items():
            if any(re.search(v,w) for w in names):stage[key]+=s
all_=sum(v for (n,k),v in tot.items() if k=='runs')
print('running samples',all_)
for (n,k),v in tot.most_common(400):
    if k=='runs' and v>all_*.004:print('%6d %4.1f%%  %s'%(v,100*v/all_,n))
for t,c,m in(('library',lib,16),('stage (overlap)',stage,14),('function, own time (K: in the kernel for it)',fun,70),('kernel, innermost first',kernel,14),('our code, with what it calls',ours,45)):
    print('--',t);[print('%6d %4.1f%%  %s'%(v,100*v/all_,n)) for n,v in c.most_common(m)]

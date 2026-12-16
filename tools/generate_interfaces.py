"""Generate Mach RPC and BSD syscall sources from the pinned Apple tree."""
from pathlib import Path
import subprocess as sp,json,re
from inspect_macho import inspect,require
src=Path('src/xnu').resolve()
out=Path('build/generated').resolve()
mach=out/'mach'
bsd=out/'bsd'
for d in [mach,bsd,bsd/'sys']:d.mkdir(parents=True,exist_ok=True)
base=Path.home()/'w/dvm'
mig=base/'toolchains/linux/toolchain/bin/migcom'
db=json.loads((base/'out/x12377/build/xnu/x86-obj/DEVELOPMENT_X86_64/compile_commands.json').read_text())
def flags(unit):
    a=json.loads(Path('build/core',unit+'.json').read_text())[:-4]
    require(a[0]=='clang')
    return a[:3]+['-I'+str(out),'-I'+str(bsd)]+a[3:]
def run(args,**kw):
    r=sp.run(args,capture_output=True,**kw)
    if r.returncode:raise ValueError(r.stderr.decode(errors='replace')[:1800])
    return r.stdout
master=src/'bsd/kern/syscalls.master'
run(['bash',master.with_name('makesyscalls.sh'),master],cwd=bsd)
run(['bash',master.with_name('makesyscalls.sh'),master,'systrace'],cwd=bsd)
for name in ('syscall.h','sysproto.h'):
    (bsd/'sys'/name).write_bytes((bsd/name).read_bytes())
units=[]
fail=[]
extra=[('device','device','device_server',True),('gssd','gssd_mach','gssd_mach',False),
       ('UserNotification','UNDRequest','UNDRequest',False),('UserNotification','UNDReply','UNDReplyServer',True)]
for item in db:
    m=re.fullmatch(r'mach/(\w+)_(server|user)\.c',item['file'])
    if not m:continue
    name,side=m.groups()
    server=side=='server'
    extra.append(('mach',name,name+'_'+side,server))
for folder,name,stem,server in extra:
    source=src/'osfmk'/folder/(name+'.defs')
    directory=out/folder
    directory.mkdir(exist_ok=True)
    c=directory/(stem+'.c')
    options=['-DKERNEL_SERVER=1'] if server else ['-DKERNEL_USER=1','-DEXC_SERVER_AUDITTOKEN=1','-DMACH_EXC_SERVER_AUDITTOKEN=1']
    params=['-mach_msg2','-server',c,'-sheader',directory/(stem+'.h'),'-user','/dev/null','-header','/dev/null'] if server else ['-maxonstack','1024','-user',c,'-header',directory/(name+'.h'),'-server','/dev/null','-sheader','/dev/null']
    try:
        pp=run(['clang','-target','x86_64-apple-macos26','-E','-x','c',*[x for x in flags('startup') if x.startswith(('-I','-D'))],*options,source])
        run([mig,'-novouchers',*params],cwd=directory,input=pp)
        units.append(c)
    except ValueError as e:
        print(c.name,str(e)[:180]);fail.append(c.name)
objects=[]
for c in units+[bsd/'init_sysent.c',bsd/'syscalls.c',bsd/'audit_kevents.c',bsd/'systrace_args.c']:
    obj=c.with_suffix('.o')
    try:
        run(flags('startup' if c.parent!=bsd else 'bsd_init')+['-c',c,'-o',obj])
        meta=inspect(str(obj))
        require(meta['arch']=='x86_64' and meta['filetype']==1)
        objects.append(obj)
    except ValueError as e:
        print(c.name,str(e)[:300]);fail.append(c.name)
print(len(objects),'objects',len(fail),'failures')
(out/'members').write_text('\n'.join(str(p) for p in objects)+'\n')
if fail:raise SystemExit(1)

"""Compile cached Apple generator output for comparison only. Never feed the native link."""
from pathlib import Path
import hashlib,json,subprocess as sp
from class_layout import derive_class
from driverkit_inputs import inventory
from inspect_macho import inspect,require
from audit_extra import kernel
from verify_types import records

b=Path('build')
out=b/'iig-research'
out.mkdir(exist_ok=True)
root=Path.home()/'w/dvm'
cache=root/'k27/iig/DEVELOPMENT_ARM64_BCM2837/iokit'
exports=root/'out/x12377/build/xnu/x86-obj/DEVELOPMENT_X86_64/iokit/DEVELOPMENT'
refs=[records(kernel,True,v) for v in (False,True)]
flags=json.loads((b/'platform/iokit__Kernel__IOService.cpp.json').read_text())
require(flags[:3]==['clang','-target','x86_64-apple-macos26'] and flags[-5]=='tools/typed_cpp.h')
flags=flags[:-6]+['-fapple-kext','-fno-c++-static-destructors','-mllvm','-disable-atexit-based-global-dtor-lowering']
report={}
members=[]
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
inputs=inventory()
for name,item in inputs.items():
    require(digest(root/'out/k27/xnu/iokit/DriverKit'/name)==item['sha256'])
    for filename in (name+'.cpp',Path(name).stem+'.h'):
        src=cache/'DriverKit'/filename
        require(src.is_file() and not src.is_symlink() and digest(src)==digest(exports/'DriverKit'/filename))
        require(src.read_bytes().startswith(b'/* iig(DriverKit-427.100.5'))
    report[name]=dict(input=item['sha256'],header=digest(src),source=digest(cache/'DriverKit'/(name+'.cpp')))
for name,detail in report.items():
    key=name+'.cpp'
    obj=out/(key+'.o')
    args=flags+['-include','tools/typed_cpp.h','-c',str(cache/'DriverKit'/key),'-o',str(obj)]
    r=sp.run(args,capture_output=True,text=True)
    (out/(key+'.log')).write_text(r.stderr)
    if r.returncode:
        detail.update(derive_class(key,args,out,r.stderr,driverkit=True))
    meta=inspect(str(obj))
    require(meta['arch']=='x86_64' and meta['filetype']==1)
    detail['sha256']=meta['sha256']
    sites=[]
    for v in (False,True):
        for k,vals in records(obj,True,v).items():
            sites.append([k,vals<=refs[v].get(k,set())])
    detail['records']=sites
    require(all(match for _,match in sites))
    print(name,sites,flush=True)
    members.append(obj)
(out/'inventory.json').write_text(json.dumps(report,indent=2))
ld=root/'toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
probe=out/'comparison.o'
baseline=b/'firehose/logging-control.o'
sp.run([ld,'-r','-keep_private_externs','-arch','x86_64','-platform_version','macos','26.0','26.1',
        '-o',probe,baseline,*members],check=True)
def imports(obj):
    return set(sp.check_output(['llvm-nm','-uj',obj],text=True).splitlines())
before=imports(baseline)
after=imports(probe)
require(not any(x.startswith(('_fki_','_xnulinux')) for x in after))
for filename,items in [('remaining',after),('resolved',before-after),('new',after-before)]:
    (out/filename).write_text(''.join(i+'\n' for i in sorted(items)))
print(len(before-after),'resolved',len(after-before),'new',len(after),'remaining')

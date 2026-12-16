"""Compile Intel units omitted by the feature filter in the initial entry probe."""
from pathlib import Path
import json,subprocess as sp
from inspect_macho import inspect,require
from verify_types import records
from audit_extra import kernel
b=Path('build')
out=b/'native-extra'
out.mkdir(exist_ok=True)
flags=json.loads((b/'entry/flags.json').read_text())
require(flags[:3]==['clang','-target','x86_64-apple-macos26'])
members=[]
for unit in ['osfmk/x86_64/cpc_x86_64.c','osfmk/x86_64/kpc_x86.c','bsd/dev/i386/cpu_memcmp_mask.s','bsd/dev/i386/cpu_copy_in_cksum.s']:
    path=Path('src/xnu')/unit
    opts=['-x','assembler-with-cpp','-DASSEMBLER'] if unit.endswith('.s') else ['-include','meta_features.h','-std=gnu17']
    obj=out/(path.stem+'.o')
    sp.run([*flags,*opts,'-c',path,'-o',obj],check=True)
    members.append(obj)
for line in (b/'platform.log').read_text().splitlines():
    if ' OK ' not in line:continue
    unit,_,digest=line.split()
    obj=b/'platform'/(unit.replace('/','__')+'.o')
    if unit!='libkern/c++/OSSerializeBinary.cpp':continue
    require(inspect(str(obj))['sha256']==digest)
    members.append(obj)
require(len(members)==5)
# Read the control configuration version only. Generate all code in this workspace.
version=(Path.home()/'w/dvm/out/x12377/build/xnu/x86-obj/xnuVersion').read_text().strip()
require(version=='25.5.0')
(out/'xnuVersion').write_text(version+'\n')
src=Path('src/xnu').resolve()
(out/'libkern').mkdir(exist_ok=True)
files=[out/'libkern/version.h',out/'version.c']
for dest,template in zip(files,['libkern/libkern/version.h.template','config/version.c.template']):
    dest.write_bytes((src/template).read_bytes())
sp.run(['perl',src/'config/newvers.pl',*files],check=True,
       env=dict(PATH='/usr/bin:/bin',SRCROOT=str(src),OBJROOT=str(out.resolve()),
                CURRENT_KERNEL_CONFIG_LC='development',KERNEL_BUILD_OBJROOT='Blade-Native27-control-b51c3e0'))
require(all('###' not in f.read_text() for f in files))
sp.run([flags[0],'-I'+str(out),*flags[1:],'-include','meta_features.h','-std=gnu17','-c',files[1],'-o',out/'version.o'],check=True)
members.append(out/'version.o')
mig=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/migcom'
directory=out.resolve()/'kextd'
directory.mkdir(exist_ok=True)
c=directory/'kextd_mach.c'
pp=sp.check_output([*flags,'-E','-x','c','-DKERNEL_USER=1',src/'osfmk/kextd/kextd_mach.defs'])
sp.run([mig,'-novouchers','-maxonstack','1024','-user',c,'-header',c.with_suffix('.h'),
        '-server','/dev/null','-sheader','/dev/null'],input=pp,cwd=directory,check=True)
for unit in [c,src/'libsa/lastkernelconstructor.c']:
    obj=out/(unit.stem+'.o')
    sp.run([*flags,'-I'+str(out.resolve()),'-include','meta_features.h','-std=gnu17','-c',unit,'-o',obj],check=True)
    members.append(obj)
report={}
for obj in members:
    m=inspect(str(obj))
    require(m['filetype']==1 and m['arch']=='x86_64')
    sites={}
    for var in (False,True):
        ref=records(kernel,True,var)
        for key,values in records(obj,True,var).items():
            sites[str(var)+key]=values<=ref.get(key,set())
    require(all(sites.values()))
    report[str(obj)]=dict(sha256=m['sha256'],sites=sites)
    print(obj,sites)
(out/'report.json').write_text(json.dumps(report,indent=2))

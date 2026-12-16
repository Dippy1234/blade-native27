"""Relocatable-only probe with the stop-before-mount IOFindBSDRoot."""
from pathlib import Path
import subprocess as sp
from inspect_macho import require,inspect
from verify_types import records
build=Path('build')
out=build/'platform-stop.o'
members=[]
for line in (build/'platform.log').read_text().splitlines():
    if ' OK ' not in line:continue
    unit,_,digest=line.split()
    if unit in ('iokit/Kernel/IOService.cpp','iokit/Kernel/IOStartIOKit.cpp','iokit/bsddev/IOKitBSDInit.cpp'):continue
    obj=build/'platform'/(unit.replace('/','__')+'.o')
    meta=inspect(str(obj))
    require(meta['sha256']==digest and meta['arch']=='x86_64' and meta['filetype']==1)
    if any(records(obj,True,v) for v in (False,True)):
        print('separate audit needed',unit)
        continue
    members.append(obj)
members.append(build/'rootprobe/IOKitBSDInit.o')
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
sp.run([ld,'-r','-arch','x86_64','-platform_version','macos','26.0','26.1','-o',out,build/'wide.o',*members],check=True)
info=inspect(str(out))
require(info['arch']=='x86_64' and info['filetype']==1)
symbols=sp.check_output(['llvm-nm',out],text=True)
require(' T _IOFindBSDRoot\n' in symbols)
out.with_suffix('.nm').write_text(symbols)
out.with_suffix('.members').write_text('\n'.join(map(str,members))+'\n')
before=set((build/'wide.unresolved').read_text().splitlines())
after=set(sp.check_output(['llvm-nm','-u','-j',out],text=True).splitlines())
require(not any(x.startswith(('_fki_','_xnulinux')) for x in after))
out.with_suffix('.unresolved').write_text('\n'.join(sorted(after))+'\n')
print(len(members),'added',len(before-after),'resolved',len(after-before),'introduced',len(after),'remaining',info['sha256'])

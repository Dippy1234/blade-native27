"""Relocatable dependency experiment. No executable output."""
from pathlib import Path
import hashlib,json,subprocess as sp,sys
from inspect_macho import require,inspect
from verify_types import records
from audit_extra import kernel
build=Path('build')
wide='--remaining' in sys.argv
baseline='expanded' if wide else 'checked'
objects=[]
refs=[records(kernel,True,v) for v in (False,True)]
def add(unit,digest,retry=False):
    folder=('remaining-retry' if retry else 'remaining') if wide else ('retry' if retry else 'providers')
    path=build/folder/(unit.replace('/','__')+'.o')
    m=inspect(str(path))
    require(m['sha256']==digest and m['filetype']==1 and m['arch']=='x86_64')
    total=0
    for v in (False,True):
        for key,values in records(path,True,v).items():
            require(values<=refs[v].get(key,set()))
            total+=1
    if retry:require(total>0)
    objects.append(path)
for line in (build/('remaining.log' if wide else 'providers-1.log')).read_text().splitlines():
    if ' OK ' in line:
        unit,_,digest=line.split()
        add(unit,digest)
if '--retry' in sys.argv:
    for unit,info in json.loads((build/('remaining-retry.json' if wide else 'retry.json')).read_text()).items():
        if info['state']=='match':add(unit,info['sha256'],True)
name='wide' if wide else 'expanded' if '--retry' in sys.argv else 'direct'
out=build/(name+'.o')
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
sp.run([ld,'-r','-arch','x86_64','-platform_version','macos','26.0','26.1','-o',out,build/(baseline+'.o'),*objects],check=True)
meta=inspect(str(out))
require(meta['arch']=='x86_64' and meta['filetype']==1)
out.with_suffix('.nm').write_bytes(sp.check_output(['llvm-nm',out]))
missing=set(sp.check_output(['llvm-nm','-u','-j',out],text=True).splitlines())
require(not any(s.startswith(('_xnulinux','_fki_')) for s in missing))
before=set((build/(baseline+'.unresolved')).read_text().splitlines())
for suffix,vals in [('unresolved',missing),('resolved',before-missing),('new',missing-before)]:
    out.with_suffix('.'+suffix).write_text(''.join(x+'\n' for x in sorted(vals)))
out.with_suffix('.members').write_text('\n'.join(map(str,objects))+'\n')
print(name,len(objects),'additional objects',len(before-missing),'resolved',len(missing-before),'new',len(missing),'unresolved',meta['sha256'])

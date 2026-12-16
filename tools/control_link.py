"""Measure dependency coverage for the older Apple source only. Never deploy."""
import json,subprocess as sp
from pathlib import Path
from inspect_macho import inspect,require
b=Path('build')
members=[]
def include(obj,digest):
    info=inspect(str(obj))
    require(info['sha256']==digest and info['arch']=='x86_64' and info['filetype']==1)
    members.append(obj)
for folder in ['retry','remaining-retry']:
    for name,item in json.loads((b/(folder+'.json')).read_text()).items():
        if item['state'] in ('different','absent'):
            include(b/folder/(name.replace('/','__')+'.o'),item['sha256'])
for unit,item in json.loads(Path('private/allocator-audit.json').read_text()).items():
    if item['state']!='match':
        include(b/'extra'/(unit+'.o'),item['sha256'])
obj=b/'control-only.o'
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
sp.run([ld,'-r','-arch','x86_64','-platform_version','macos','26.0','26.1','-o',obj,b/'interfaces.o',*members],check=True)
before=set((b/'interfaces.unresolved').read_text().splitlines())
after=set(sp.check_output(['llvm-nm','-u','-j',obj],text=True).splitlines())
require(not any(x.startswith(('_fki_','_xnulinux')) for x in after))
for k,data in [('members',map(str,members)),('unresolved',after),('resolved',before-after),('new',after-before)]:
    obj.with_suffix('.'+k).write_text('\n'.join(sorted(data))+'\n')
print(len(members),'objects added',len(before-after),'resolved',len(after-before),'introduced',len(after),'remaining')

"""Strict layout experiment only. Never stage this profiling-disabled research kernel."""
from link_diagnostic import flags,ld
from verify_types import records
from inspect_macho import inspect,require
from pathlib import Path
import subprocess as sp,json,difflib
b=Path('build').resolve()
out=b/'iig-research'
key='libkern__c++__OSKext.cpp'
cfg=json.loads((b/'platform'/(key+'.json')).read_text())
src=Path(cfg[-3])
require(src==Path('src/xnu/libkern/c++/OSKext.cpp').resolve() and cfg[0]=='clang')
orig=src.read_text()
pos=orig.index('\n{\n',orig.index('\nint\nOSKextGrabPgoDataLocked('))+3
end=orig.index('\n}',pos)
modified=orig[:pos]+'''#ifdef BLADE_RESEARCH_NO_PGO_EXPORT
    return ENOTSUP;
#else
'''+orig[pos:end]+'\n#endif'+orig[end:]
(out/'no-pgo.patch').write_text(''.join(difflib.unified_diff(orig.splitlines(True),modified.splitlines(True),fromfile='a/libkern/c++/OSKext.cpp',tofile='b/libkern/c++/OSKext.cpp')))
(out/'OSKext.cpp').write_text(modified)
new=out/'OSKext.o'
args=cfg[:-6]+['-I'+str(src.parent),'-include',b/'classes'/(key+'.h'),'-DBLADE_RESEARCH_NO_PGO_EXPORT',
        '-fno-c++-static-destructors','-fapple-kext','-mllvm','-disable-atexit-based-global-dtor-lowering',
        '-c',out/'OSKext.cpp','-o',new]
with (out/'compile.log').open('w') as log:sp.run(args,stderr=log,check=True)
members=list(map(Path,(b/'abi-control.members').read_text().splitlines()))
old=b/'kernel-cpp'/(key+'.o')
for var in (False,True):require(records(old,True,var)==records(new,True,var))
members[members.index(old)]=new
last=b/'native-extra/lastkernelconstructor.o'
members.remove(last)
def add(path,data):
    require(inspect(str(path))['sha256']==data['sha256'])
    members.append(path)
add(b/'firehose/firehose.o',json.loads((b/'firehose/report.json').read_text()))
add(b/'kernel-cpp/iokit__Kernel__IONVRAM.cpp.o',json.loads((b/'nvram-probe.json').read_text()))
for name,data in json.loads((out/'inventory.json').read_text()).items():
    add(out/(name+'.cpp.o'),data)
members.append(last)
require(len(set(members))==len(members) and b/'rootprobe/IOKitBSDInit.o' in members)
require(all(p.resolve().is_relative_to(b) and p.suffix=='.o' for p in members))
probe=out/'kernel.layout-probe'
from symbolsets import generate
from blade_cpu import archive
aliases,symbolsets=generate(out)
cmd=[ld,*flags,'-alias_list',aliases,'-sectcreate','__LINKINFO','__symbolsets',symbolsets,
     '-segprot','__LINKINFO','r--','r--','-map',out/'kernel.map','-o',probe,
     '-force_load',archive(b),*members]
with (out/'link.log').open('w') as log:sp.run(cmd,stderr=log,check=True)
meta=inspect(str(probe))
require(meta['arch']=='x86_64' and meta['filetype']==2)
(out/'kernel.json').write_text(json.dumps(meta,indent=2))
print(meta['sha256'],hex(meta['rip']))

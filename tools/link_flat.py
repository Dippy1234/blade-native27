"""Single-pass relocatable control. Preserve private externs across object groups."""
from pathlib import Path
import subprocess as sp, json, sys
from inspect_macho import inspect,require
b=Path('build').resolve()
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
core='startup sched_prim bootprofile vm_init bsd_init ubc_subr pe_init pe_bootargs pe_kprintf pe_interrupt'
objects=[b/'core'/(unit+'.o') for unit in core.split()]
objects.extend(b/'extra'/name for name in ('processor.o','thread.o'))
for name in ['expanded.members','wide.members','platform-stop.members','generated/members',
             'control-only.members','class-control.members','source-control.members']:
    for line in (b/name).read_text().splitlines():
        p=Path(line).resolve(strict=True)
        require(p.is_relative_to(b) and p.suffix=='.o' and p.is_file())
        objects.append(p)
require(len(objects)==len(set(objects)) and b/'rootprobe/IOKitBSDInit.o' in objects)
require(not any(p.name.endswith('IOKitBSDInit.cpp.o') for p in objects))
extra='--extra' in sys.argv
if extra:
    for name,data in json.loads((b/'native-extra/report.json').read_text()).items():
        path=Path(name).resolve(strict=True)
        require(path.is_relative_to(b) and inspect(str(path))['sha256']==data['sha256'])
        require(all(data['sites'].values()) and path not in objects)
        objects.append(path)
out=b/('native-control.o' if extra else 'flat-control.o')
sp.run([ld,'-r','-keep_private_externs','-arch','x86_64','-platform_version','macos','26.0','26.1',
        '-o',out,'-force_load',b/'entry/intel.a',*objects],check=True)
meta=inspect(str(out))
require(meta['arch']=='x86_64' and meta['filetype']==1)
def symbols(*flags):
    return set(sp.check_output(['llvm-nm','-j',*flags,out],text=True).splitlines())
after=symbols('-u')
defined=symbols('--defined-only','--extern-only')
require({'_IOFindBSDRoot','_ipc_port_copy_send_any_locked','_bsd_init'}<=defined)
require(not after&defined and not any(x.startswith(('_fki_','_xnulinux')) for x in after|defined))
before=set((b/('flat-control.unresolved' if extra else 'source-control.unresolved')).read_text().splitlines())
for suffix,items in [('members',map(str,objects)),('unresolved',after),('resolved',before-after),('new',after-before)]:
    out.with_suffix('.'+suffix).write_text(''.join(x+'\n' for x in sorted(items)))
print(len(objects),'objects plus entry archive',len(before-after),'resolved',len(after-before),'introduced',len(after),'remaining')

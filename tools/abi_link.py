"""Relocatable experiment with Apple's static destructor policy and VM export aliases."""
from pathlib import Path
import json,subprocess as sp
from inspect_macho import require,inspect
b=Path('build').resolve()
work=b/'kernel-cpp'
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
members=list(map(Path,(b/'native-control.members').read_text().splitlines()))
report=json.loads((work/'report.json').read_text())
for old,data in report.items():
    p=Path(old)
    new=Path(data['output'])
    require(p in members and new.parent==work and p.name==new.name)
    require(inspect(old)['sha256']==data['input'] and inspect(str(new))['sha256']==data['sha256'])
    members[members.index(p)]=new
from kld_segments import bootstrap,sections
raw=work/"libsa__bootstrap.cpp.o"
kld=work/"bootstrap-kld.o"
kld.write_bytes(bootstrap(raw.read_bytes()))
members[members.index(raw)]=kld
value=work/"OSValueObject.o"
require(inspect(str(value))["sha256"]==json.loads(value.with_suffix(".json").read_text())["sha256"])
members.append(value)
io=work/'ioconf.o'
require(inspect(str(io))['sha256']==json.loads(io.with_suffix('.json').read_text())['sha256'])
last=b/'native-extra/lastkernelconstructor.o'
members.remove(last)
members.append(last)
members.insert(-1,io)
require(len(set(members))==len(members) and b/'rootprobe/IOKitBSDInit.o' in members)
require(members[-1].name=='lastkernelconstructor.o' and all(p.resolve().is_relative_to(b) for p in members))
def symbols(obj,*opts):
    return set(sp.check_output(['llvm-nm','-j',*opts,obj],text=True).splitlines())
old=b/'native-control.o'
before=symbols(old,'-u')
defined=symbols(old,'--defined-only','--extern-only')
config=Path('src/xnu/config')
sp.run(['bash',config/'generate_linker_aliases.sh',work/'all.exp',config/'Private.exports',config/'Unsupported.exports'],check=True)
aliases={}
for line in (work/'all.exp').read_text().splitlines():
    fields=line.split()
    if len(fields)!=2 or fields[1] not in before:continue
    target,alias=fields
    require(target in defined and aliases.setdefault(alias,target)==target)
require(set(aliases)=={'_mach_vm_allocate','_mach_vm_deallocate','_vm_allocate'})
aliasfile=work/'vm.exp'
aliasfile.write_text(''.join(f'{target} {alias}\n' for alias,target in aliases.items()))
out=b/'abi-control.o'
sp.run([ld,'-r','-keep_private_externs','-arch','x86_64','-platform_version','macos','26.0','26.1',
        '-alias_list',aliasfile,'-o',out,'-force_load',b/'entry/intel.a',*members],check=True)
meta=inspect(str(out))
require(meta['arch']=='x86_64' and meta['filetype']==1)
layout={(name,seg) for _,name,seg,size in sections(out.read_bytes()) if size}
require({(b"__text",b"__KLD"),(b"__mod_term_func",b"__KLDDATA"),(b"__mod_init_func",b"__KLDDATA")}<=layout)
after=symbols(out,'-u')
defs=symbols(out,'--defined-only','--extern-only')
print(len(report),'recompiled',len(before-after),'resolved',len(after-before),'introduced',len(after),'remaining')
print('new',sorted(after-before)[:12])
require({'_pseudo_inits','_IOFindBSDRoot','_bsd_init',*aliases}<=defs)
require(not after&defs and not any(x.startswith(('_fki_','_xnulinux')) for x in after|defs))
require('___cxa_atexit' not in after)
for suffix,items in [('members',map(str,members)),('unresolved',after),('resolved',before-after),('new',after-before)]:
    out.with_suffix('.'+suffix).write_text(''.join(x+'\n' for x in sorted(items)))

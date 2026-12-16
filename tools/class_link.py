"""Measure C++ coverage on the non-deployable control, using only checked additions."""
from pathlib import Path
import json, subprocess as sp
from collections import Counter
from audit_extra import kernel
from verify_types import records
from inspect_macho import inspect, require

b=Path('build')
refs=[records(kernel,True,var) for var in (False,True)]
pending={line.split()[0].replace('/','__') for line in (b/'platform.log').read_text().splitlines()
         if 'constexpr variable' in line}
report={}
members=[]
excluded=[]
for line in (b/'classes.log').read_text().splitlines():
    key,detail=line.split(' ',1)
    require(key in pending)
    pending.remove(key)
    if detail.startswith('unresolved '):
        report[key]=dict(state='unresolved',error=detail)
        continue
    data=json.loads(detail)
    path=b/'classes'/(key+'.o')
    meta=inspect(str(path))
    require(meta['arch']=='x86_64' and meta['filetype']==1 and meta['sha256']==data['sha256'])
    sites=[]
    for var in (False,True):
        for name,vals in records(path,True,var).items():
            sites.append(dict(name=name,variable=var,match=vals<=refs[var].get(name,set())))
    state='absent' if not sites else 'match' if all(s['match'] for s in sites) else 'different'
    report[key]=dict(state=state,sites=sites,**data)
    if state=='match':members.append(path)
    elif not key.startswith('iokit__Tests__'):excluded.append(path)
require(not pending and members)
(b/'classes.json').write_text(json.dumps(report,indent=2))
print(Counter(v['state'] for v in report.values()))
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
def measure(obj,baseline,members):
    sp.run([ld,'-r','-arch','x86_64','-platform_version','macos','26.0','26.1','-o',obj,baseline,*members],check=True)
    def imports(path):
        return set(sp.check_output(['llvm-nm','-u','-j',path],text=True).splitlines())
    before=imports(baseline)
    after=imports(obj)
    require(not any(s.startswith(('_fki_','_xnulinux')) for s in after))
    for suffix,items in [('members',map(str,members)),('unresolved',after),('resolved',before-after),('new',after-before)]:
        obj.with_suffix('.'+suffix).write_text(''.join(x+'\n' for x in sorted(items)))
    print(len(before-after),'resolved',len(after-before),'introduced',len(after),'remaining')

measure(b/'class-control.o',b/'control-only.o',members)
# Older source only. These additional records failed the cross-version check.
measure(b/'source-control.o',b/'class-control.o',excluded)

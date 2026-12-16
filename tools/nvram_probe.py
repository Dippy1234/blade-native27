"""Compile-only symbol measurement for Apple's older NVRAM implementation."""
from class_layout import compile_class
from audit_extra import kernel
from verify_types import records
from inspect_macho import require,inspect
from pathlib import Path
import json,subprocess as sp
b=Path('build')
key='iokit__Kernel__IONVRAM.cpp'
report=compile_class(key,nvram=True)
obj=b/'kernel-cpp'/(key+'.o')
require(inspect(str(obj))['sha256']==report['sha256'])
report['sites']=[]
for var in (False,True):
    ref=records(kernel,True,var)
    for k,values in records(obj,True,var).items():
        for value in values:
            report['sites'].append(dict(name=k,variable=var,value=value,match=value in ref.get(k,set())))
require(report['sites'])
before=set((b/'abi-control.unresolved').read_text().splitlines())
def names(path,flag):
    return set(sp.check_output(['llvm-nm','-j','--extern-only',flag,path],text=True).splitlines())
report['provides']=sorted(before&names(obj,'--defined-only'))
report['additional']=sorted(names(obj,'-u')-before-names(b/'abi-control.o','--defined-only'))
(b/'nvram-probe.json').write_text(json.dumps(report,indent=2))
print(len(report['provides']),'providers',len(report['additional']),'additional imports',
      sum(not row['match'] for row in report['sites']),'unmatched allocator records, isolated from ABI link')

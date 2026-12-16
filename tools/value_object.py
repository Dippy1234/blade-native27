"""Inspect the concrete OSValueObject specialization and compile its allocator site."""
from class_layout import cx,signature,template
from pathlib import Path
from inspect_macho import require,inspect
from audit_extra import kernel
from verify_types import records
import subprocess as sp,json
out=Path('build/kernel-cpp')
a=json.loads(Path('build/platform/libkern__c++__OSValueObject.cpp.json').read_text())
p=Path(a[-3])
require(a[0]=='clang' and a[-5]=='tools/typed_cpp.h' and p==Path('src/xnu/libkern/c++/OSValueObject.cpp').resolve())
# Ask libclang for the instantiated member types using an in-memory alias.
args=a[1:-6]+['-D__builtin_xnu_type_summary(T)=4','-D__builtin_xnu_type_signature(T)=""',
              '-D__builtin_xnu_types_compatible(A,B)=__is_same(A,B)']
unit=cx.Index.create().parse(str(p),args=args,unsaved_files=[
    (str(p),p.read_text()+'\ntypedef OSValueObject<int> BladeValueType;\n')])
require(not any(d.severity>=3 for d in unit.diagnostics))
alias,=[c for c in unit.cursor.get_children() if c.spelling=='BladeValueType']
t=alias.underlying_typedef_type.get_canonical()
sig=signature(t)
require(t.spelling=='OSValueObject<int>' and set(sig)=={'1','2'})
h=out/'value.h'
line=f'    if (!__builtin_strcmp(name,"{t.spelling}") && sizeof(T)=={t.get_size()}) return {{6,"{sig}"}};\n'
h.write_text(template[template.index('namespace blade'):template.index('#define SITE')]+line+template[template.index('    __builtin_trap();'):])
obj=out/'OSValueObject.o'
sp.run([*a[:-5],h,'-fno-c++-static-destructors','-fapple-kext','-mllvm',
        '-disable-atexit-based-global-dtor-lowering','-c',p,'-o',obj],check=True)
sites=records(obj,True)
require(set(sites)=={'site.'+t.spelling,'site.T'} and not records(obj,True,True))
ref=records(kernel,True)
require(sites['site.'+t.spelling]==ref['site.'+t.spelling])
require(sites['site.T']<=ref['site.T'])
obj.with_suffix('.json').write_text(json.dumps(dict(size=t.get_size(),signature=sig,sha256=inspect(str(obj))['sha256'])))
print(t.spelling,t.get_size(),sig)

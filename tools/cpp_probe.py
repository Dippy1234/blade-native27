"""Isolated C++ feasibility probe. Cross-version hypotheses never enter the kernel link."""
from pathlib import Path
import re,json,subprocess as sp
from verify_types import records
from audit_extra import kernel
from inspect_macho import require,inspect
out=Path('build/cpp-probe')
out.mkdir(exist_ok=True)
ref=records(kernel,True)
template=Path('tools/typed_cpp.h').read_text()
lines=[]
for site,values in sorted(ref.items()):
    if not site.startswith('site.'):continue
    ty=site[5:]
    if not re.fullmatch(r'(IO|_IO|OS|_OS)[a-zA-Z0-9_]+',ty):continue
    layouts={(sig,size) for sig,flags,size in values}
    if len(layouts)!=1:continue
    sig,size=layouts.pop()
    if not re.fullmatch('[0123]+',sig) or len(sig)*8!=size:continue
    mask=sum(1<<int(c) for c in set(sig))
    lines.append(f'    if (!__builtin_strcmp(name,"{ty}") && sizeof(T)=={size}) return {{{mask},"{sig}"}};')
h=out/'reference.h'
h.write_text(template.replace('    __builtin_trap();','\n'.join(lines)+'\n    __builtin_trap();'))
for line in Path('build/platform.log').read_text().splitlines():
    if 'constexpr variable' not in line:continue
    name=line.split()[0].replace('/','__')
    a=json.loads(Path('build/platform',name+'.json').read_text())
    require(a[0]=='clang' and a[-2]=='-o' and a[-3].endswith('.cpp'))
    a[a.index('tools/typed_cpp.h')]=str(h)
    obj=out/(name+'.o')
    a[-1]=str(obj)
    r=sp.run(a,capture_output=True,text=True)
    obj.with_suffix('.log').write_text(r.stderr)
    if not r.returncode:
        print(name,inspect(str(obj))['sha256'],flush=True)
    else:print(name,'unresolved',flush=True)

"""Recompile static destructor users with the kernel flags from MakeInc.def."""
import json,subprocess as sp
from pathlib import Path
from inspect_macho import inspect,require
from verify_types import records
b=Path('build').resolve()
out=b/'kernel-cpp'
out.mkdir(exist_ok=True)
members=(b/'native-control.members').read_text().splitlines()
symbols=sp.check_output(['llvm-nm','-A','-j','-u',*members],text=True,stderr=sp.DEVNULL)
targets=sorted({Path(s.split(': ')[0]) for s in symbols.splitlines() if s.endswith(': ___cxa_atexit')})
require(targets)
report={}
for path in targets:
    group=path.parent.name
    require(path.is_relative_to(b) and group in ('classes','platform','extra'))
    if group=='extra':
        a=json.loads((b/'core'/path.with_suffix('.json').name).read_text())
        a=a[:-4]+['-include','tools/typed_cpp.h',*a[-4:]]
    else:
        a=json.loads((b/'platform'/path.with_suffix('.json').name).read_text())
        if group=='classes':
            require(a[-5]=='tools/typed_cpp.h')
            a[-5]=str(path.with_suffix('.h'))
    require(a[0]=='clang' and a[-4]=='-c' and Path(a[-3]).resolve().is_relative_to(Path('src/xnu').resolve()))
    obj=out/path.name
    args=a[:-4]+['-fno-c++-static-destructors','-fapple-kext','-mllvm','-disable-atexit-based-global-dtor-lowering','-c',a[-3],'-o',obj]
    r=sp.run(args,capture_output=True,text=True)
    obj.with_suffix('.log').write_text(r.stderr)
    if r.returncode:raise ValueError((path,r.stderr[:650]))
    for var in (False,True):
        require(records(path,True,var)==records(obj,True,var))
    info=inspect(str(obj))
    require(info['arch']=='x86_64' and info['filetype']==1)
    report[str(path)]=dict(input=inspect(str(path))['sha256'],output=str(obj),sha256=info['sha256'])
    print(path.name,flush=True)
(out/'report.json').write_text(json.dumps(report,indent=2))

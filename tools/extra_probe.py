from layout_probe import header
from pathlib import Path
import json,subprocess as sp
from inspect_macho import inspect
out=Path('build/extra')
out.mkdir(exist_ok=True)
failures=[]
for f in 'processor kalloc task thread kern_exec vfs_subr IOStartIOKit IOService'.split():
    a=json.loads(Path('build/core/'+f+'.json').read_text())
    h=Path('tools/typed_cpp.h')
    if not f.startswith('IO'):
        h=out/(f+'.h')
        h.write_text(header(a))
    obj=out/(f+'.o')
    obj.unlink(missing_ok=True)
    a=a[:-4]+['-include',str(h),'-c',a[-3],'-o',str(obj)]
    r=sp.run(a,capture_output=True,text=True)
    if r.returncode:failures.append(f)
    obj.with_suffix('.log').write_text(r.stderr)
    print(f, next((l for l in r.stderr.splitlines() if 'error:' in l),'failed') if r.returncode else inspect(str(obj))['sha256'])
if failures:raise SystemExit(failures)

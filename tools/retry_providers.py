"""Retry C units with allocator diagnostics using isolated, per-file layout headers."""
import sys,json,subprocess as sp
from pathlib import Path
from layout_probe import header
from inspect_macho import inspect,require
from verify_types import records
src=Path('src/xnu').resolve()
wide='--remaining' in sys.argv
out=Path('build/remaining-retry' if wide else 'build/retry')
summary=out.with_suffix('.json')
log=Path('build/remaining.log' if wide else 'build/providers-1.log')
out.mkdir(exist_ok=True)
kernel=Path('../macos27/root/new/System/Library/Kernels/kernel')
refs=[records(kernel,True,v) for v in (False,True)]
def run(unit):
    name=unit.replace('/','__')
    base=Path('build/remaining' if wide else 'build/providers')/name
    a=json.loads(Path(str(base)+'.json').read_text())
    require(a[0]=='clang' and a[-3]==str(src/unit) and a[-2]=='-o')
    h=out/(name+'.h')
    h.write_text(header(a))
    obj=out/(name+'.o')
    obj.unlink(missing_ok=True)
    r=sp.run(a[:-4]+['-include',str(h),'-c',a[-3],'-o',str(obj)],capture_output=True,text=True)
    obj.with_suffix('.log').write_text(r.stderr)
    if r.returncode:return {'state':'compile failure','reason':next((l for l in r.stderr.splitlines() if 'error:' in l),'unknown')}
    return evaluate(obj)

def evaluate(obj):
    info=inspect(str(obj))
    require(info['arch']=='x86_64' and info['filetype']==1)
    sites=[]
    for v in (False,True):
        for key,values in records(obj,True,v).items():
            sites.append([key,values<=refs[v].get(key,set())])
    status='absent' if not sites else 'match' if all(s[1] for s in sites) else 'different'
    return {'state':status,'sites':sites,'sha256':info['sha256']}
report={}
completed={l.split()[0] for l in Path('build/retry-4.log').read_text().splitlines() if l.endswith((' match',' different'))} if '--resume' in sys.argv else set()
if '--failed-only' in sys.argv or (wide and summary.exists()):report=json.loads(summary.read_text())
for line in log.read_text().splitlines():
    unit=line.split()[0]
    if not unit.endswith('.c') or '__builtin_xnu' not in line:continue
    if unit in report and wide and '--failed-only' not in sys.argv:continue
    if unit in report and 'failure' not in report[unit]['state']:continue
    try:
        if '--resume' in sys.argv and unit in completed:
            info=evaluate(out/(unit.replace('/','__')+'.o'))
        else:info=run(unit)
    except (ValueError,RuntimeError,sp.CalledProcessError) as e:
        info={'state':'analysis failure','reason':str(e)[:500]}
    report[unit]=info
    if wide:
        tmp=summary.with_suffix('.tmp')
        tmp.write_text(json.dumps(report,indent=2))
        tmp.replace(summary)
    print(unit,info['state'],flush=True)
summary.write_text(json.dumps(report,indent=2))

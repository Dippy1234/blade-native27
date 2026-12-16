import argparse
from pathlib import Path
import collections,subprocess,json
cfg=Path.home()/'w/dvm/out/x12377/build/xnu/x86-obj/DEVELOPMENT_X86_64'
objs=[p for p in cfg.rglob('*') if p.suffix in ('.o','.cpo') and p.is_file()]
parser=argparse.ArgumentParser()
parser.add_argument('--classes',action='store_true')
classes=parser.parse_args().classes
s=set(Path('build/class-control.unresolved' if classes else 'build/control-only.unresolved').read_text().split())
d=collections.defaultdict(list)
for l in subprocess.run(['llvm-nm','-A','-j','--defined-only','--extern-only',*objs],stderr=subprocess.DEVNULL,stdout=subprocess.PIPE,text=True).stdout.splitlines():
 p,_,name=l.partition(': ')
 if name in s:d[Path(p).name].append(name)
print(len(d),len(set().union(*d.values())),sorted([(len(v),k) for k,v in d.items()],reverse=True)[:22])
Path('build/class-imports.json' if classes else 'build/imports.json').write_text(json.dumps(d,indent=2))

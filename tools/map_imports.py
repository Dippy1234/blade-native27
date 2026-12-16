import argparse
from pathlib import Path
import collections,subprocess,json
cfg=Path.home()/'w/dvm/out/x12377/build/xnu/x86-obj/DEVELOPMENT_X86_64'
objs=[p for p in cfg.rglob('*') if p.suffix in ('.o','.cpo') and p.is_file()]
parser=argparse.ArgumentParser()
group=parser.add_mutually_exclusive_group()
group.add_argument('--classes',dest='prefix',action='store_const',const='class-')
group.add_argument('--source',dest='prefix',action='store_const',const='source-')
group.add_argument('--flat',dest='prefix',action='store_const',const='flat-')
group.add_argument('--native',dest='prefix',action='store_const',const='native-')
group.add_argument('--abi',dest='prefix',action='store_const',const='abi-')
prefix=parser.parse_args().prefix or ''
target=prefix+'control' if prefix else 'control-only'
s=set(Path(f'build/{target}.unresolved').read_text().split())
d=collections.defaultdict(list)
for l in subprocess.run(['llvm-nm','-A','-j','--defined-only','--extern-only',*objs],stderr=subprocess.DEVNULL,stdout=subprocess.PIPE,text=True).stdout.splitlines():
 p,_,name=l.partition(': ')
 if name in s:d[Path(p).name].append(name)
print(len(d),len(set().union(*d.values())),sorted([(len(v),k) for k,v in d.items()],reverse=True)[:22])
Path(f'build/{prefix}imports.json').write_text(json.dumps(d,indent=2))

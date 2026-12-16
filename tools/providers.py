"""Use only symbol names from the reference to prioritize stock Apple source files."""
from pathlib import Path
from collections import defaultdict
import sys,json,subprocess as sp,re
base=Path.home()/'w/dvm/out'
cfg=base/'x12377/build/xnu/x86-obj/DEVELOPMENT_X86_64'
objects={}
for item in json.loads((cfg/'compile_commands.json').read_text()):
    p=Path(item['file'])
    old=base/'k27/xnu'
    if not p.is_relative_to(old):continue
    u=str(p.relative_to(old))
    obj=Path(item['directory'])/item['output']
    if (re.fullmatch(r'(osfmk|bsd|pexpert|libkern|iokit|security)/[A-Za-z0-9_./+-]+\.(c|cpp)',u)
        and '..' not in u and (Path('src/xnu')/u).is_file() and obj.resolve().is_relative_to(cfg)
        and obj.suffix=='.o' and obj.is_file()):objects[str(obj)]=u
wide='--remaining' in sys.argv
missing=set(Path('build/expanded.unresolved' if wide else 'build/checked.unresolved').read_text().splitlines())
sources=defaultdict(set)
for line in sp.check_output(['llvm-nm','-A','-j','--defined-only','--extern-only',*objects],text=True).splitlines():
    obj,sep,name=line.partition(': ')
    if name in missing:sources[objects[obj]].add(name)
ranked={k:sorted(v) for k,v in sorted(sources.items(),key=lambda e:(-len(e[1]),e[0]))}
if wide:
    already=set(json.loads(Path('build/providers.json').read_text()))
    ranked={u:ranked.get(u,[]) for u in dict.fromkeys([*ranked,*sorted(objects.values())]) if u not in already}
Path('build/remaining.json' if wide else 'build/providers.json').write_text(json.dumps(ranked,indent=2))
print(len(objects),'objects indexed,',len(ranked),'candidate sources,',len(set().union(*sources.values())),'symbols covered')
for k in list(ranked)[:15]:print(len(ranked[k]),k)

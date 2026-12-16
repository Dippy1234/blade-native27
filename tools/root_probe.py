"""Build an isolated replacement for IOFindBSDRoot, leaving native sources clean."""
import json,subprocess as sp
from pathlib import Path
from inspect_macho import inspect,require
base=Path('build/rootprobe')
base.mkdir(exist_ok=True)
src=Path('src/xnu/iokit/bsddev/IOKitBSDInit.cpp').resolve()
text=src.read_text()
start=text.index('kern_return_t\nIOFindBSDRoot(')
end=text.index('\n}',start)+2
stage=base/src.name
stage.write_text(text[:start]+'#include "probe.inc"\n'+text[end:])
a=json.loads(Path('build/core/IOStartIOKit.json').read_text())
require(a[0]=='clang' and a[-3].endswith('/IOStartIOKit.cpp'))
obj=base/'IOKitBSDInit.o'
args=a[:-4]+['-Irootprobe','-I'+str(src.parent),'-include','tools/typed_cpp.h','-c',stage,'-o',obj]
sp.run(args,check=True)
d=inspect(str(obj))
require(d['arch']=='x86_64' and d['filetype']==1)
print(d['arch'],d['sha256'])

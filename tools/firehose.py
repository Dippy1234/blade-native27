"""Build Apple libdispatch's kernel logging unit using the pinned XNU firehose headers."""
from pathlib import Path
import subprocess as sp,json,hashlib
from inspect_macho import require,inspect
from verify_types import records
b=Path('build')
out=b/'firehose'
repo=Path.home()/'w/dvm/out/x12377/refer-libdispatch'
rev='701f4d1a24ae9c6863901bbbb22624b7d1b87321'
files=['src/firehose/firehose_buffer.c','src/firehose/firehose_buffer_internal.h',
       'src/firehose/firehose_inline_internal.h','os/firehose_buffer_private.h','LICENSE']
hashes={}
for name in files:
    raw=sp.check_output(['git','--no-optional-locks','-C',repo,'show',rev+':'+name])
    path=out/name
    path.parent.mkdir(exist_ok=True,parents=True)
    require(not path.is_symlink() and path.resolve().is_relative_to(b.resolve()))
    path.write_bytes(raw)
    hashes[name]=hashlib.sha256(raw).hexdigest()
a=json.loads((b/'core/bsd_init.json').read_text())
require(a[:3]==['clang','-target','x86_64-apple-macos26'])
obj=out/'firehose.o'
args=a[:3]+['-I'+str(out),'-Isrc/xnu/libkern/firehose']+a[3:-4]+['-MD','-MF',out/'firehose.d','-c',out/files[0],'-o',obj]
sp.run(args,check=True)
meta=inspect(str(obj))
require(meta['arch']=='x86_64' and meta['filetype']==1 and not any(records(obj,True,v) for v in (False,True)))
(out/'report.json').write_text(json.dumps(dict(revision=rev,inputs=hashes,sha256=meta['sha256']),indent=2))
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
baseline=b/'abi-control.o'
linked=out/'logging-control.o'
sp.run([ld,'-r','-keep_private_externs','-arch','x86_64','-platform_version','macos','26.0','26.1',
        '-o',linked,baseline,obj],check=True)
def imports(path):
    return set(sp.check_output(['llvm-nm','-uj',path],text=True).splitlines())
before=imports(baseline)
after=imports(linked)
require(before-after=={s for s in before if s.startswith('___firehose_')} and not after-before)
require(inspect(str(linked))['filetype']==1)
(out/'remaining').write_text(''.join(x+'\n' for x in sorted(after)))
print(len(before-after),'resolved',len(after),'remaining')

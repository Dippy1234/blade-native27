"""Test native startup and userspace entry dependencies. Never replay hosted commands."""
from pathlib import Path
import sys
import subprocess as sp,json,re,hashlib
from inspect_macho import require
src=Path('src/xnu').resolve()
out=Path('build/core')
out.mkdir(exist_ok=True)
base=Path.home()/'w/dvm/out/x12377'
root=base/'build/xnu/x86-obj'
config=root/'DEVELOPMENT_X86_64'
db=json.loads((config/'compile_commands.json').read_text())
prefix=str(Path.home()/'w/dvm/out/k27/xnu')+'/'
units='''osfmk/kern/startup.c osfmk/kern/sched_prim.c osfmk/kern/kalloc.c osfmk/kern/task.c osfmk/kern/processor.c osfmk/kern/thread.c osfmk/kern/bootprofile.c osfmk/vm/vm_init.c bsd/kern/bsd_init.c bsd/kern/kern_exec.c bsd/kern/ubc_subr.c bsd/vfs/vfs_subr.c iokit/Kernel/IOStartIOKit.cpp iokit/Kernel/IOService.cpp pexpert/i386/pe_init.c pexpert/i386/pe_bootargs.c pexpert/i386/pe_kprintf.c pexpert/i386/pe_interrupt.c'''.split()
wide='--remaining' in sys.argv
batch=wide or '--providers' in sys.argv
if '--platform' in sys.argv:
    batch=True
    out=Path('build/platform')
    out.mkdir(exist_ok=True)
    units=sorted({r['file'][len(prefix):] for r in db if r['file'].startswith(prefix) and r['file'].endswith('.cpp')
        and re.fullmatch(r'[A-Za-z0-9_./+-]+',r['file']) and '..' not in r['file']
        and (src/r['file'][len(prefix):]).is_file()})
    units.extend('osfmk/corecrypto/'+k+'.c' for k in ['ccdrbg','cccbc','ccmode_gcm_gf_mult','ccmode_gcm_mult_h'])
elif batch:
    out=Path('build/remaining' if wide else 'build/providers')
    out.mkdir(exist_ok=True)
    ranked=json.loads(Path('build/remaining.json' if wide else 'build/providers.json').read_text())
    units=[u for u in ranked if u not in units and not u.startswith(('osfmk/i386/','osfmk/x86_64/','osfmk/kdp/ml/'))]
    require(all(re.fullmatch(r'(osfmk|bsd|pexpert|libkern|iokit|security)/[A-Za-z0-9_./+-]+\.(c|cpp)',u) and '..' not in u and (src/u).resolve().is_relative_to(src) for u in units))
failed=[]
for u in units:
    unit=Path(u)
    name=unit.parts[0]
    records=[d for d in db if d['file']==prefix+u]
    if not records:
        print(u,'no config')
        failed.append(u)
        continue
    a=records[0]['arguments']
    defs=[a[i+1] for i,v in enumerate(a) if v=='-D' and not a[i+1].startswith(('XNULINUX','XNU_NATIVE_CS','GUNYAH','FKI'))]
    require(all(re.fullmatch(r'[A-Za-z_0-9=. ()*/]+',x) for x in defs))
    cfg=config/name/'DEVELOPMENT'
    groups='osfmk bsd libkern iokit pexpert libsa security san'.split()
    inc=[cfg,src/name,src,src/'osfmk',Path('build/entry')]+[src/x for x in groups]+[src/'EXTERNAL_HEADERS',src/'osfmk/libsa',base/'kdk/System/Library/KernelSupport']+[root/'EXPORT_HDRS'/x for x in groups]
    private=base/'kdk/System/Library/Frameworks/Kernel.framework/Versions/A/PrivateHeaders'
    inc.extend([base/'fakeroot-x86/usr/local/include/kernel',base/'fakeroot-x86/usr/local/include',private,private/'platform',Path(sp.check_output(['clang','-print-resource-dir'],text=True).strip())/'include'])
    opts=['-std=gnu++20','-fno-rtti','-fno-exceptions'] if unit.suffix=='.cpp' else ['-std=gnu17']
    if (cfg/'meta_features.h').exists():opts+=['-include','meta_features.h']
    if '--platform' in sys.argv:
        if unit.suffix=='.cpp':opts+=['-include','tools/typed_cpp.h']
        else:opts+=['-I'+str(src/'EXTERNAL_HEADERS/corecrypto')]
    obj=out/((u.replace('/','__') if batch else unit.stem)+'.o')
    obj.unlink(missing_ok=True)
    args=['clang','-target','x86_64-apple-macos26','-nostdinc','-ffreestanding','-mkernel','-mno-red-zone','-msoft-float','-fblocks','-fno-common','-O2',*['-I'+str(i) for i in inc],*['-D'+x for x in defs],*opts,'-c',str(src/u),'-o',str(obj)]
    obj.with_suffix('.json').write_text(json.dumps(args))
    r=sp.run(args,text=True,capture_output=True)
    obj.with_suffix('.log').write_text(r.stderr)
    if r.returncode:
        failed.append(u)
        print(u,next((l.split('error:')[-1] for l in r.stderr.splitlines() if 'error:' in l),r.stderr[:140]))
    else:
        print(u,'OK',hashlib.sha256(obj.read_bytes()).hexdigest())
print(len(units)-len(failed),'of',len(units))
if failed:raise SystemExit(1)

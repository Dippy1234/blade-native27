"""Compile stock source with reference config as data only. No external command replay."""
from pathlib import Path
import re,json,subprocess as sp,hashlib
from inspect_macho import inspect
src=Path('src/xnu').resolve()
base=Path.home()/'w/dvm/out/x12377'
root=base/'build/xnu/x86-obj'
cfg=root/'DEVELOPMENT_X86_64/osfmk/DEVELOPMENT'
out=Path('build/entry').resolve()
out.mkdir(exist_ok=True)
args=next(d['arguments'] for d in json.load(open(cfg.parent.parent/'compile_commands.json')) if d['file'].endswith('/i386_init.c'))
defs=[args[i+1] for i,v in enumerate(args) if v=='-D' and not args[i+1].startswith(('XNULINUX','XNU_NATIVE_CS','GUNYAH','FKI'))]
if not all(re.fullmatch(r"[A-Za-z_0-9=. ()*/]+",x) for x in defs):raise ValueError("config")
inc=[out,cfg,src,src/'osfmk']+[src/x for x in 'osfmk bsd libkern iokit pexpert libsa security san'.split()]+[src/'EXTERNAL_HEADERS',src/'osfmk/libsa',base/'fakeroot-x86/usr/local/include/kernel',base/'fakeroot-x86/usr/local/include',base/'kdk/System/Library/Frameworks/Kernel.framework/Versions/A/PrivateHeaders']
(out/"san").mkdir(exist_ok=True)
for h in (src/"san").glob("*/*.h"):(out/"san"/h.name).write_bytes(h.read_bytes())
inc.extend([inc[-1]/"platform",root/"EXPORT_HDRS/osfmk",root/"EXPORT_HDRS/bsd"])
inc.append(Path(sp.check_output(['clang','-print-resource-dir'],text=True).strip())/'include')
flags=['clang','-target','x86_64-apple-macos26','-nostdinc','-ffreestanding','-mkernel','-mno-red-zone','-msoft-float','-fblocks','-fno-common','-O2',*['-I'+str(i) for i in inc],*['-D'+x for x in defs]]
(out/'flags.json').write_text(json.dumps(flags))
def compile_unit(name,opts):
    if name in ('i386/locks_i386.c','i386/cpu_topology.c'):
        opts=['-include',str(Path('tools/typed_probe.h').resolve())]+opts
    sp.run(flags+opts+['-MD','-MF',out/(Path(name).stem+'.d'),src/'osfmk'/name],check=True)
c=['-include','meta_features.h','-std=gnu17']
compile_unit('i386/genassym.c',c+['-S','-o',out/'genassym.s'])
vals=re.findall(r'DEFINITION__define__(\w+):\s*\.ascii\s+"\$?(-?\d+)"',(out/'genassym.s').read_text())
if len(vals)<50:raise ValueError('offset extraction')
(out/'assym.s').write_text(''.join(f'#define {k} {v}\n#define {k}_NUM {v}\n' for k,v in vals))
units={'x86_64/start.s'}
for line in (src/'osfmk/conf/files.x86_64').read_text().splitlines():
    if re.match(r'^osfmk/(i386|x86_64)/[\w/]+\.[cs]\s+standard',line):
        units.add(line.split()[0][6:])
    elif re.match(r'^osfmk/(i386|x86_64|kdp/ml)/[\w/]+\.[cs]\s+optional',line):
        path,_,feature,*rest=line.split()
        if feature.upper() in defs or feature in ('hibernation','mach_kdp'):
            units.add(path[6:])
failed=[]
for file in sorted(units):
    obj=out/(Path(file).stem+'.o')
    try:
        compile_unit(file,(['-x','assembler-with-cpp','-DASSEMBLER'] if file.endswith('.s') else c)+['-c','-o',obj])
    except sp.CalledProcessError:
        failed.append(file)
        continue
    info=inspect(str(obj))
    print(file,info['arch'],info['sha256'],flush=True)
    (obj.with_suffix('.nm')).write_bytes(sp.check_output(['llvm-nm',obj]))
print('Failures',failed)
if failed:raise SystemExit(1)
sp.run(['python3','tools/verify_types.py'],check=True)
members=[out/(Path(x).stem+'.o') for x in sorted(units)]
if len(set(members))!=len(units):raise ValueError('duplicate object')
archive=out/'intel-new.a'
if archive.exists():archive.unlink()
sp.run(['llvm-ar','rcsD',archive,*members],check=True)
print('Intel archive',len(members),hashlib.sha256(archive.read_bytes()).hexdigest())
archive.replace(out/'intel.a')

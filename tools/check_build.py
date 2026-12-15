import subprocess as sp,sys,shutil,pathlib
from inspect_macho import inspect
P=pathlib.Path
src=P('src/xnu')
out=P('build').resolve()
out.mkdir(exist_ok=True)
def run(*args):
    return sp.check_output(args,text=True)
rev=run('git','-C',src,'rev-parse','HEAD').strip()
print(rev,run('clang','--version'))
if rev!='b51c3e042d71e1e6a72de1fd4681f5f9d8a8dc86':
    sys.exit('Review new revision first')
(out/'changes.patch').write_text(run('git','-C',src,'diff','ac9718fb1af618d5ce8678d0dc6e8a58f252216f'))
for t in 'make clang ld64.lld xcrun mig migcom dsymutil iig kmutil codesign'.split():
    print(t,shutil.which(t))
for unit in ('bcopy','bzero','start'):
    dest=out
    if unit=='start':
        dest=out/'probe'
        dest.mkdir(exist_ok=True)
        gen=P.home()/'w/dvm/out/x12377/build/xnu/x86-obj/DEVELOPMENT_X86_64/osfmk/DEVELOPMENT'
        if not gen.exists():continue
        for h in ['debug.h','assym.s']:
            shutil.copyfile(gen/h,dest/h)
        print('Reference offsets only, excluded from native link')
    obj=dest/(unit+'.o')
    sp.run(['clang','-target','x86_64-apple-macos26','-ffreestanding','-mno-red-zone','-DASSEMBLER','-DKERNEL','-DXNU_KERNEL_PRIVATE','-Isrc/xnu/osfmk','-Isrc/xnu/bsd','-Isrc/xnu/EXTERNAL_HEADERS','-I'+str(dest),'-x','assembler-with-cpp','-c',src/('osfmk/x86_64/'+unit+'.s'),'-o',obj],check=True)
    print(inspect(str(obj)),run('llvm-nm',obj))
if not P('/usr/bin/xcrun').exists():
    sys.exit('makedefs/MakeInc.cmd:127 requires /usr/bin/xcrun -sdk macosx.internal -show-sdk-path')
sdk=run('/usr/bin/xcrun','-sdk','macosx.internal','-show-sdk-path').strip()
if not sdk or not P(sdk).is_dir():sys.exit('missing internal SDK')
sp.run(['make','-C',src,'-j2','SDKROOT='+sdk,'ARCH_CONFIGS=X86_64','KERNEL_CONFIGS=DEVELOPMENT',*[x+'ROOT='+str(out/x) for x in ['OBJ','DST','SYM']]],check=True)
kernel=out/'OBJ/kernel.development'
info=inspect(str(kernel))
print(info)
if info.get('arch')!='x86_64' or info['filetype']!=2 or not info.get('uuid'):sys.exit('bad kernel')
(out/'symbols').write_text(run('llvm-nm',kernel))
imports=run('llvm-nm','-u',kernel)
if imports.strip():sys.exit('review imports '+imports)

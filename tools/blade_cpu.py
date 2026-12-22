"""Build a separate Intel archive for the Blade research kernel."""
import hashlib,json,shutil,subprocess as sp
from pathlib import Path
from inspect_macho import require,inspect
from verify_types import records

def archive(build,surface=False):
    out=build/('surface-cpu' if surface else 'blade-cpu')
    out.mkdir(exist_ok=True)
    src=Path('src/xnu/osfmk/i386/cpuid.c')
    patch=Path('patches/0005-surface-tigerlake-up3.patch' if surface else 'patches/0003-blade-tigerlake-h.patch')
    local=out/'cpuid.c'
    require(hashlib.sha256(src.read_bytes()).hexdigest()=='bbc0182e3c0ad0c7a1d3af410863c360aebc84dd75c80a1c4aba17375e7232e4')
    shutil.copyfile(src,local)
    sp.run(['git','apply','--unidiff-zero','-p3','--directory='+str(out.relative_to(Path.cwd()))],input=patch.read_bytes(),check=True)
    flags=json.loads((build/'entry/flags.json').read_text())
    require(flags[0]=='clang' and flags[1:3]==['-target','x86_64-apple-macos26'])
    obj=out/'cpuid.o'
    sp.run([*flags,'-include','meta_features.h','-std=gnu17','-I'+str(src.parent),
            '-c',local,'-o',obj],check=True)
    old=build/'entry/cpuid.o'
    for var in (True,False):require(records(old,True,var)==records(obj,True,var))
    def symbols(p):
        return sorted(sp.check_output(['llvm-nm','-gj',p],text=True).splitlines())
    require(symbols(old)==symbols(obj))
    original=build/'entry/intel.a'
    result=out/'intel.a'
    shutil.copyfile(original,result)
    sp.run(['llvm-ar','rcsD',result,obj],check=True)
    def members(p):return sp.check_output(['llvm-ar','t',p]).splitlines()
    require(members(original)==members(result) and members(result).count(b'cpuid.o')==1)
    got = sp.check_output(['llvm-ar','p',result,'cpuid.o'])
    want = obj.read_bytes()
    require(got == want or (got.startswith(want) and len(got) - len(want) < 8 and set(got[len(want):]) <= {10}))
    require(inspect(str(obj))['sha256']!=inspect(str(old))['sha256'])
    report={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in (src,patch,local,old,obj,original,result)}
    (out/'report.json').write_text(json.dumps(report,indent=2))
    return result

if __name__=='__main__':print(archive(Path('build').resolve()))

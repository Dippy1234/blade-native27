"""Builds our own copy of the translator (build/hao-jit, hao, MIT) without make: hao_build.py OUT. Only changed files are compiled again.
HAO_SRC: another source folder (hao's runtime, after hao/generated_code.py). HAO_CC: another compiler; without ours, the clang of Apple's command line tools."""
import os,re,shlex,subprocess,sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
R=Path(os.environ.get('HAO_SRC','build/hao-jit/runtime')).resolve();out=Path(sys.argv[1]).resolve();out.mkdir(parents=True,exist_ok=True)
text=(R/'Makefile').read_text().replace('\\\n',' ')
def words(name):
    w=[]
    for perf,line in re.findall(r'(ifdef PERF\n)?^'+name+r' \+?:?= (.*)$',text,re.M):
        if not perf:w+=[x for x in line.split() if x.endswith('.c')]
    return w
own=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang';CC=os.environ.get('HAO_CC') or (str(own) if own.exists() else '/usr/bin/clang')
base=['-arch','x86_64','-mmacosx-version-min=27.0','-march=x86-64-v2']
flags=base+['-std=gnu11','-O2','-g','-ffp-contract=off','-w','-Iinclude','-I../cryptex/swift','-Isrc','-Isrc/gen','-Isrc/translate','-Isrc/aot','-Isrc/bridge/abi','-Isrc/bridge/swift','-Isrc/loader','-mcx16',f'-ffile-prefix-map={R}=.']
flags+=shlex.split(os.environ.get('HAO_EXTRA',''))   # test builds, in a folder of their own
src=words('CORE')+words('RT')+(['src/aot/perf.c'] if 'HAO_PERF_BUILD' in os.environ.get('HAO_EXTRA','') else [])+['../cryptex/swift/hao/swmd_provider.c','src/bridge/abi/bridge_x86_64.S']
newest=max(p.stat().st_mtime for d in ('include/hao','src','../cryptex/swift/hao') for p in (R/d).rglob('*') if p.suffix in ('.h','.inc'))
def one(s):
    o=out/(s.replace('../','').replace('/','_')+'.o')
    if o.exists() and o.stat().st_mtime>max(newest,(R/s).stat().st_mtime):return o,''
    r=subprocess.run([CC,*flags,*(['-fexceptions'] if s.endswith('cxxstr.c') else []),*(['-DHAO_SWIFT_VALUE_RUNTIME'] if 'swiftvalue/' in s else []),'-c',s,'-o',str(o)],cwd=R,capture_output=True,text=True)
    return o,(f'{s}:\n{r.stderr[:1500]}' if r.returncode else '')
with ThreadPoolExecutor(6) as pool:done=list(pool.map(one,src))
bad=[e for _,e in done if e]
if bad:print('\n'.join(bad),len(bad),'of',len(src),'failed');sys.exit(1)
run=lambda *a:subprocess.run([CC,*a],cwd=R,check=True)
run(*base,'-dynamiclib','-install_name','@rpath/libhao.dylib','-o',str(out/'libhao.dylib'),*(str(o) for o,_ in done),'-lobjc','-lffi')
F=[*base,'-O2','-w','-Iinclude']
run(*F,'-dynamiclib','-install_name','@rpath/libhao_identity.dylib','-o',str(out/'libhao_identity.dylib'),'src/loader/process_identity.c','src/loader/oslog.c','src/loader/native_bundle_identity.c','-lobjc','-Wl,-U,_hao_cli_routed_start_version')
run(*F,'-o',str(out/'hao'),'src/front/cli.c',f'-L{out}','-lhao','-lhao_identity','-Wl,-rpath,@executable_path')
print('built',len(src),'files')
for f,more in (('libhao.dylib',()),('libhao_identity.dylib',()),('hao',('--entitlements',str(R/'tools/hao.entitlements')))):
    subprocess.run(['/usr/bin/codesign','-s','-','-f',*more,str(out/f)],check=True,capture_output=True)

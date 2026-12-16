"""Inventory DriverKit declarations and optionally generate fresh interfaces with Apple's iig."""
from pathlib import Path
import argparse, hashlib, json, re, shutil, subprocess as sp, tempfile
from inspect_macho import require

def inventory():
    source=Path('src/xnu/iokit/DriverKit')
    providers=json.loads(Path('build/native-imports.json').read_text())
    missing=set(Path('build/native-control.unresolved').read_text().splitlines())
    result={}
    for path in sorted(source.glob('*.iig')):
        data=path.read_bytes()
        deps=sorted(set(re.findall(r'#include\s*[<"]DriverKit/(\w+\.iig)[>"]',data.decode())))
        imports=sorted(set(providers.get(path.name+'.cpo',[])))
        require(set(imports)<=missing)
        result[path.name]=dict(sha256=hashlib.sha256(data).hexdigest(),includes=deps,imports=imports)
    require(result and all(set(v['includes'])<=result.keys() for v in result.values()))
    require(all(k[:-4] in result for k in providers if k.endswith('.iig.cpo')))
    return result

def generate(inputs,tool,sdk):
    require(tool.is_file() and sdk.is_dir())
    src=Path('src/xnu').resolve()
    out=Path(tempfile.mkdtemp(prefix='iig-',dir='build')).resolve()
    print('Generating in',out)
    flags=['-I'+str(src/x) for x in ('iokit','osfmk','bsd','EXTERNAL_HEADERS')]
    flags+=['-I'+str(Path('build/generated/bsd').resolve()),'-isysroot',sdk,'-x','c++','-std=gnu++2b',
            '-D__IIG=1','-DDRIVERKIT_PRIVATE=1','-DPRIVATE_WIFI_ONLY=1','-target','x86_64-apple-macos26']
    for name,item in inputs.items():
        path=src/'iokit/DriverKit'/name
        require(hashlib.sha256(path.read_bytes()).hexdigest()==item['sha256'])
        header=out/(path.stem+'.h')
        impl=out/(name+'.cpp')
        sp.run([tool,'--def',path,'--header',header,'--impl',impl,'--framework-name','DriverKit','--',*flags],
               check=True,cwd=out)
        require(all(f.is_file() and f.stat().st_size for f in (header,impl)))
    (out/'inputs.json').write_text(json.dumps(inputs,indent=2))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--generate',action='store_true')
    parser.add_argument('--iig',default=shutil.which('iig'))
    parser.add_argument('--sdk')
    args=parser.parse_args()
    inputs=inventory()
    Path('build/driverkit-inputs.json').write_text(json.dumps(inputs,indent=2))
    print(len(inputs),'definitions',len(set().union(*(v['imports'] for v in inputs.values()))),'imports')
    if args.generate:
        if not args.iig or not args.sdk:parser.error('generation needs an iig executable and --sdk directory')
        generate(inputs,Path(args.iig).resolve(),Path(args.sdk).resolve())

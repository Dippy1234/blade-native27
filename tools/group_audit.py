"""Compare the grouped candidate with staged 26B131 files, reading APFS extents directly."""
import hashlib,json,plistlib,sys
from pathlib import Path
from apfs_files import Volume
from system_image import START,regular,system,require,BASE

def digest(volume,path):
    h=hashlib.sha256()
    for block in volume.chunks(path,2<<30):h.update(block)
    return h.hexdigest()

def inspect_group(out,full=False):
    verified,=Path('build').glob('runtime-26B131-*/verified.json')
    expected=json.loads(verified.read_text())
    with regular(out/'disk.img') as f:
        start=START*512
        size=209301504*512
        m=system(f,start,size)
        sysvol=Volume(f,start,size,m['volume_block'])
        pre=Volume(f,start,size,m['members']['Preboot']['block'])
        data=Volume(f,start,size,m['members']['Data']['block'])
        info=plistlib.loads(sysvol.read('System/Library/CoreServices/SystemVersion.plist'))
        require(info['ProductBuildVersion']=='26B131')
        data.lookup('System')
        paths={'SystemRoot':(sysvol,''),'RuntimeAdditions':(sysvol,''),
               'CryptexOS':(pre,'Cryptexes/OS/'),'CryptexApp':(pre,'Cryptexes/App/')}
        keys=['SystemRoot/sbin/launchd','SystemRoot/usr/lib/dyld','RuntimeAdditions/usr/libexec/hao',
              'RuntimeAdditions/usr/lib/hao/libhao.dylib','RuntimeAdditions/usr/lib/hao/libhao_identity.dylib']
        results={}
        for name in expected if full else keys:
            group,rel=name.split('/',1)
            vol,prefix=paths[group]
            try:
                results[name]='matched' if digest(vol,prefix+rel)==expected[name]['sha256'] else 'different'
            except FileNotFoundError:results[name]='missing'
            except (ValueError,IndexError):results[name]='unresolved'
        for key in keys:require(results[key]=='matched')
        print('Launch chain matched',len(keys),flush=True)
        base=BASE/'root/ros/System/Library/dyld'
        for suffix in (['','.01','.02','.03','.04','.05','.06','.map','.atlas'] if full else ['.map']):
            name='dyld_shared_cache_x86_64'+suffix
            current=digest(pre,'Cryptexes/OS/System/Library/dyld/'+name)
            with regular(base/name) as src:checksum=hashlib.file_digest(src,'sha256').hexdigest()
            results[name]='matched' if current==checksum else 'different'
            print(name,results[name],flush=True)
        return results

if __name__=='__main__':
    out=Path(sys.argv[1])
    require(out.resolve().parent==Path('build').resolve() and out.name.startswith('system-26B131-group-'))
    report=inspect_group(out,True)
    (out/'files.json').write_text(json.dumps(report,indent=2))
    print({r:list(report.values()).count(r) for r in set(report.values())})

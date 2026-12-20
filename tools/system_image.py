"""Create a private, disposable GPT test file. No block device or mount support."""
import hashlib,json,os,plistlib,shutil,subprocess as sp,tempfile,uuid,zipfile
from pathlib import Path
from apfs_system import regular,system,require
BASE=Path.home()/'macos27'
START=133120
APFS='7C3457EF-0000-11AA-AA11-00306543ECAC'
ESP='C12A7328-F81F-11D2-BA4B-00A0C93EC93B'

def source():
    with regular(BASE/'dl/UniversalMac_27.2.1_26B131_Restore.ipsw') as f,zipfile.ZipFile(f) as z:
        info=z.getinfo('BuildManifest.plist')
        require(info.file_size<128<<20)
        m=plistlib.loads(z.read(info))
        require(m['ProductBuildVersion']=='26B131')
        paths={i['Manifest']['OS']['Info']['Path'] for i in m['BuildIdentities'] if 'OS' in i['Manifest']}
        require(paths=={'141-12228-174.dmg.aea'} and paths.issubset(z.namelist()))
    return BASE/'img/141-12228-174.dmg'

def stream(f,size,out=None,sparse=False):
    h=hashlib.sha256()
    while size:
        chunk=f.read(min(size,8<<20))
        require(chunk)
        if out:
            if sparse and chunk.count(0)==len(chunk):out.seek(len(chunk),os.SEEK_CUR)
            else:require(out.write(chunk)==len(chunk))
        h.update(chunk)
        size-=len(chunk)
    return h.hexdigest()

def layout(img,size):
    sp.run(['sfdisk','--verify',img],check=True)
    table=json.loads(sp.check_output(['sfdisk','--json',img]))['partitiontable']
    require(table['label']=='gpt' and table['sectorsize']==512)
    a,b=table['partitions']
    require((a['type'].upper(),a['start'],a['size'])==(ESP,2048,131072))
    require((b['type'].upper(),b['start'],b['size'])==(APFS,START,size//512))
    ids=[str(uuid.UUID(i['uuid'])).upper() for i in (a,b)]
    require(ids[0]!=ids[1] and all(uuid.UUID(s).int for s in ids))
    return dict(esp=ids[0],partition=ids[1])

def prepare():
    os.umask(0o077)
    with regular(source()) as src:
        size=os.fstat(src.fileno()).st_size
        meta=system(src,0,size)
        require(size==14289993728 and not meta['grouped'] and shutil.disk_usage('build').free>size+(4<<30))
        out=Path(tempfile.mkdtemp(dir='build',prefix='system-26B131-'))
        print(out,flush=True)
        img=out/'disk.img'
        with img.open('xb') as f:f.truncate(16<<30)
        spec=f"""label: gpt
start=2048,size=131072,type={ESP},name=BladeProbe
start={START},size={size//512},type={APFS},name=SystemProbe
"""
        sp.run(['sfdisk','--no-reread','--no-tell-kernel',img],input=spec,text=True,check=True)
        ids=layout(img,size)
        require(meta['volume'] not in ids.values())
        with img.open('r+b') as f:
            src.seek(0)
            f.seek(START*512)
            digest=stream(src,size,f)
            f.flush()
            require(system(f,START*512,size)==meta)
            f.seek(START*512)
            require(stream(f,size)==digest)
        report=dict(build='26B131',**ids,**meta,system_sha256=digest,installed=False,transfer=False)
        (out/'system.json').write_text(json.dumps(report,indent=2))
        print('APFS readback matched',digest,flush=True)
        return out


def binding(f,meta):
    def block(n):
        require(0<=n<meta['size']//4096)
        f.seek(START*512+n*4096)
        return f.read(4096)
    from apfs_system import field
    omap=field(block(meta['checkpoint']),160)
    tree=field(block(omap),48)
    members=meta.get('members',{})
    indices=[0,meta['checkpoint'],omap,tree]+[members[k]['block'] for k in sorted(members)]+[meta['volume_block']]
    def array(name,value):
        return 'static const unsigned char '+name+'[]={'+','.join(map(str,value))+'};'
    return '\n'.join(['#define BLADE_SYSTEM 1',f'#define ROOT_START {START}ULL',
        f'#define ROOT_SECTORS {meta["size"]//512}ULL',
        f'#define ROOT_VOLUME "{meta["volume"]}"',f'#define ROOT_PARTITION "{meta["partition"]}"',
        array('volume_id',uuid.UUID(meta['volume']).bytes),array('esp_id',uuid.UUID(meta['esp']).bytes_le),
        array('partition_id',uuid.UUID(meta['partition']).bytes_le),
        'static const unsigned long long root_blocks[][2]={'+','.join(
            '{%dULL,%dULL}'%(n,field(block(n),0)) for n in indices)+'};',''])

def compile_bound_efi(work,config,ranges,extra=(),*,name='BOOTX64',objects=(),image_base=None):
    binary=work/(name+'.EFI')
    obj=work/(name+'.obj')
    sp.run(['clang','-Isrc/xnu/pexpert','-include',ranges,'-include',config,'--target=x86_64-pc-windows-msvc',
        '-DBLADE_PREFLIGHT',*extra,'-Wall','-Wextra','-Werror','-O2','-ffreestanding','-fshort-wchar','-fno-stack-protector',
        '-mno-red-zone','-c','efi/main.c','-o',obj],check=True)
    base=[] if image_base is None else [f'/base:{image_base:#x}']
    sp.run(['lld-link','/timestamp:0','/nodefaultlib','/machine:x64','/subsystem:efi_application','/entry:efi_main',*base,
            '/out:'+str(binary),obj,*objects],check=True)
    return binary


def finish(out,previous=None):
    from image import make_esp
    from collection_probe import OUT,checked_layout
    from readback import check
    from pe import verify
    require(out.resolve().parent==Path('build').resolve() and not out.is_symlink() and out.name.startswith('system-26B131-'))
    img=out/'disk.img'
    meta=json.loads((out/'system.json').read_text())
    with regular(img) as f:
        inode=os.fstat(f.fileno())
        require(inode.st_nlink==1 and inode.st_size==((100 if 'members' in meta else 16)<<30))
        ids=layout(img,meta['size'])
        data=system(f,START*512,meta['size'])
        require(all(meta[k]==v for k,v in {**ids,**data}.items()))
        f.seek(2048*512)
        if previous is None:
            require(not any(f.read(64<<20)))
        else:
            require(previous.parent.parent==out and previous.name=='esp.img' and previous.parent.name.startswith('efi-'))
            with regular(previous) as old:
                require(os.fstat(old.fileno()).st_size==64<<20 and f.read(64<<20)==old.read())
        header=binding(f,meta)
    work=Path(tempfile.mkdtemp(dir=out,prefix='efi-'))
    config=work/'binding.h'
    config.write_text(header)
    sp.run(['bash','efi/preflight.sh','--collection'],check=True)
    ranges=Path('build/preflight-collection/range.h')
    binary=compile_bound_efi(work,config,ranges)
    loader=binary.read_bytes()
    verify(loader)
    payload=OUT/'zero-slide.bin'
    require(checked_layout()['sha256']==hashlib.sha256(payload.read_bytes()).hexdigest())
    esp=work/'esp.img'
    with esp.open('xb') as f:f.truncate(64<<20)
    data=make_esp(esp,loader,payload)
    with os.fdopen(os.open(img,os.O_RDWR|os.O_NOFOLLOW),'r+b') as f:
        current=os.fstat(f.fileno())
        require(os.path.samestat(inode,current) and current.st_nlink==1 and inode.st_mtime_ns==current.st_mtime_ns)
        f.seek(2048*512)
        require(f.write(data)==len(data))
        f.flush()
        f.seek(START*512)
        require(stream(f,meta['size'])==meta['system_sha256'])
    require(layout(img,meta['size'])==ids)
    check(img,binary,payload)
    (out/'verified-esp.json').write_text(json.dumps(dict(directory=work.name,efi_sha256=hashlib.sha256(loader).hexdigest(),
        collection_sha256=hashlib.sha256(payload.read_bytes()).hexdigest(),system_sha256=meta['system_sha256'],
        transfer=False),indent=2))
    print('Verified EFI and APFS diagnostic',img,'No transfer or installation')
    return work

if __name__=='__main__':finish(prepare())

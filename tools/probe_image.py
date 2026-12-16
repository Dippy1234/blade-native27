"""Create a new private GPT diagnostic file only. No disk or firmware operations."""
import hashlib,json,os,subprocess,tempfile
from pathlib import Path
from image import make_esp,run
from inspect_macho import require
from readback import check
from pe import verify

ROOT=Path('build')
ESP_TYPE='C12A7328-F81F-11D2-BA4B-00A0C93EC93B'
PROBES=('vstart/ENTRY','idt/IDT','platform-entry/PLATFORM','tables-entry/TABLES',
        'maps-entry/MAPS','switch-entry/SWITCH','cpu-entry/CPU','clock-entry/CLOCK')

def inputs():
    fallback=ROOT/'EFI/BOOT/BOOTX64.EFI'
    probes={Path(key).name.ljust(8).encode()+b'EFI':ROOT/(key+'.EFI') for key in PROBES}
    require(len(probes)==len(PROBES))
    return fallback,probes

def make():
    os.umask(0o077)
    require(ROOT.resolve()==Path.cwd()/'build')
    run('bash','efi/build.sh')
    fallback,probes=inputs()
    digests={}
    for path in (fallback,*probes.values()):
        require(path.resolve().is_relative_to(ROOT.resolve()) and path.is_file() and not path.is_symlink())
        blob=path.read_bytes()
        verify(blob)
        digests[path.name]=hashlib.sha256(blob).hexdigest()
    require(len(set(digests.values()))==9 and fallback.stat().st_size<1048576)
    out=Path(tempfile.mkdtemp(dir=ROOT,prefix='probe-set-'))
    esp=out/'esp.img'
    disk=out/'disk.img'
    with esp.open('xb') as f:f.truncate(256<<20)
    with disk.open('xb') as f:f.truncate(260<<20)
    layout=f'label: gpt\nstart=2048,size=524288,type={ESP_TYPE},name=BladeDiagnostics\n'
    run('sfdisk','--no-reread','--no-tell-kernel',disk,input=layout,text=True)
    parts=json.loads(subprocess.check_output(['sfdisk','--json',disk]))['partitiontable']['partitions']
    require(len(parts)==1 and parts[0]['start']==2048 and parts[0]['size']==524288
            and parts[0]['type'].upper()==ESP_TYPE)
    data=make_esp(esp,fallback.read_bytes(),None,probes)
    with disk.open('r+b') as f:
        f.seek(1<<20)
        require(f.write(data)==len(data))
        f.seek(1<<20)
        require(f.read(len(data))==data)
    run('sfdisk','--verify',disk)
    check(disk,fallback,probes=probes)
    with disk.open('rb') as f:digest=hashlib.file_digest(f,'sha256').hexdigest()
    report=dict(sha256=digest,files=digests,default='EFI/BOOT/BOOTX64.EFI',
                optional='EFI/PROBES',installer=False,executed=False,physical_write=False)
    (out/'verified.json').write_text(json.dumps(report,indent=2))
    print(disk,digest)
    return disk

if __name__=='__main__':make()

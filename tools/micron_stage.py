"""Bind the APFS collection EFIs to the physical Micron layout and rehearse it.

Nothing here opens a block device. The rehearsal builds a sparse regular file
with the Micron's exact GPT geometry (docs/micron-plan.md) and boots it
read-only under OVMF.
"""
import argparse,hashlib,json,os,re,shutil,struct,subprocess,tempfile,time,uuid
from pathlib import Path
from inspect_macho import require
from system_image import compile_bound_efi
from image import make_esp
import pe

PAIRED=Path('build/root-mount-izkusv8e')
SYSTEM=Path('build/system-26B131-group-5moi1w0g/disk.img')
OUT=Path('build/micron-stage')
DISK_SECTORS=1000215216
ESP_START,ESP_SECTORS=2048,2097152
ESP_UUID='3DCBF6D9-FD02-45C8-9F52-99FC6B4A60B4'
ROOT_START,ROOT_SECTORS=2099200,209301504
ROOT_UUID='150DABFE-BF74-4F1D-895B-19031510D09E'
IMAGE_ROOT_START=133120
ESP_TYPE='C12A7328-F81F-11D2-BA4B-00A0C93EC93B'
APFS_TYPE='7C3457EF-0000-11AA-AA11-00306543ECAC'

def micron_binding(paired=PAIRED):
    text=(paired/'binding.h').read_text()
    require(f'#define ROOT_START {IMAGE_ROOT_START}ULL' in text and f'#define ROOT_SECTORS {ROOT_SECTORS}ULL' in text)
    require(f'#define ROOT_PARTITION "{ROOT_UUID}"' in text)
    esp=','.join(map(str,uuid.UUID(ESP_UUID).bytes_le))
    text,n=re.subn(r'static const unsigned char esp_id\[\]=\{[0-9,]+\};',
                   'static const unsigned char esp_id[]={'+esp+'};',text)
    require(n==1)
    text=text.replace(f'#define ROOT_START {IMAGE_ROOT_START}ULL',
                      f'#define ROOT_START {ROOT_START}ULL\n#define ESP_SECTORS {ESP_SECTORS}ULL')
    if desktop(paired):
        # macOS writes to the container, so its blocks cannot be compared with the image's any more.
        container=uuid.UUID(json.loads((SYSTEM.parent/'system.json').read_text())['container']).bytes
        text,n=re.subn(r'static const unsigned long long root_blocks\[\]\[2\]=.*;\n','',text)
        text,m=re.subn(r'static const unsigned char volume_id\[\]=.*;\n','',text)
        require(n==m==1)
        text+='#define BLADE_WRITABLE_ROOT 1\nstatic const unsigned char container_id[]={'+','.join(map(str,container))+'};\n'
    return text

# amfi_get_out_of_my_way: macOS 27's own Intel programs here are not signed by Apple. blade-setup-done: go to the
# login screen, the first setup needs Metal. The two limits: XNU panics when a device register takes over 125 ms.
# dk=0: no DriverKit drivers. This Intel system has no DriverKit library, so AppleUserHIDDrivers took the keyboard and
# crashed; without it the kernel's own IOHIDEventDriver gets its turn.
# -vi2c-force-polling: how the owner's OpenCore ran the trackpad; it needs no GPIO controller.
# For a diagnosis only, they cost speed: blade-watch=1 (profile of WindowServer), blade-trackpad-report=1, more names in blade-log.
# msgbuf: the largest allowed, so that report still finds the first driver messages.
DESKTOP_ARGS=' halt_restart_timeout=10 blade-crash=1 blade-exits=1 blade-log=WindowServer blade-skip=modelmanagerd,xprotectd,rapportd blade-bt=0 blade-watch=1 msgbuf=1048576 dk=0 -vi2c-force-polling amfi_get_out_of_my_way=1 blade-setup-done=1 phyreadmaxus=2000000 phywritemaxus=2000000'

def desktop(paired):
    return not json.loads((paired/'verified.json').read_text())['stop_after_marker']

def build(paired=PAIRED):
    identity=(paired/'root_identity.h').read_text()
    require(paired.name.startswith('root-mount-') and 'BLADE_VM_DISK' not in identity)   # never stage a VM-only kernel
    OUT.mkdir(exist_ok=True)
    for name in ('range.h','transition.obj'):
        shutil.copyfile(paired/name,OUT/name)
    (OUT/'binding.h').write_text(micron_binding(paired))
    returning=compile_bound_efi(OUT,OUT/'binding.h',OUT/'range.h',['-DBLADE_ACPI_SNAPSHOT'])
    # Same check with the 30-second results screen: the plain one returns before it can be read.
    visible=compile_bound_efi(OUT,OUT/'binding.h',OUT/'range.h',['-DBLADE_ACPI_SNAPSHOT','-DBLADE_VISIBLE'],name='CHECK')
    meta=json.loads((paired/'kernel.json').read_text())
    layout=json.loads((paired/'collection/layout.json').read_text())
    entry_point=meta['rip']-layout['base']+0x100000
    entry=compile_bound_efi(OUT,OUT/'binding.h',OUT/'range.h',
        ['-DBLADE_ACPI_SNAPSHOT','-DBLADE_COLLECTION_ENTRY','-DBLADE_VISIBLE','-DBLADE_STOP_ON_PANIC',f'-DBLADE_ENTRY={entry_point}',
         *([f'-DBLADE_EXTRA_ARGS="{DESKTOP_ARGS}"'] if desktop(paired) else [])],
        name='APFS-ENTRY',objects=[OUT/'transition.obj'],image_base=0x10000000)
    raw=(OUT/'transition.obj').read_bytes()
    size,offset,_=struct.unpack_from('<III',raw,36)
    stub=raw[offset:offset+size]
    for efi in (returning,visible,entry):
        data=efi.read_bytes()
        pe.verify(data)
        require(ROOT_UUID.encode() in data)
    require(stub not in returning.read_bytes() and stub not in visible.read_bytes() and entry.read_bytes().count(stub)==1)
    collection=paired/'collection/zero-slide.bin'
    report=dict(returning_sha256=hashlib.sha256(returning.read_bytes()).hexdigest(),
                check_sha256=hashlib.sha256(visible.read_bytes()).hexdigest(),
                entry_sha256=hashlib.sha256(entry.read_bytes()).hexdigest(),
                collection_sha256=hashlib.sha256(collection.read_bytes()).hexdigest(),
                esp=dict(start=ESP_START,sectors=ESP_SECTORS,uuid=ESP_UUID),
                root=dict(start=ROOT_START,sectors=ROOT_SECTORS,uuid=ROOT_UUID),installed=False)
    (OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n')
    return returning,entry,collection,report

def copy_sparse(src,dst,src_offset,dst_offset,length,chunk=1<<20):
    """Copy a byte range, skipping all-zero chunks. Returns SHA-256 of the range."""
    h=hashlib.sha256()
    zero=bytes(chunk)
    with src.open('rb') as a,dst.open('r+b') as b:
        a.seek(src_offset)
        done=0
        while done<length:
            data=a.read(min(chunk,length-done))
            require(data)
            h.update(data)
            if data!=zero[:len(data)]:
                b.seek(dst_offset+done)
                b.write(data)
            done+=len(data)
    return h.hexdigest()

def range_sha(path,offset,length,chunk=1<<20):
    h=hashlib.sha256()
    with path.open('rb') as f:
        f.seek(offset)
        left=length
        while left:
            data=f.read(min(chunk,left))
            require(data)
            h.update(data)
            left-=len(data)
    return h.hexdigest()

def micron_image(folder,returning,collection):
    disk=folder/'micron.img'
    with disk.open('xb') as f:f.truncate(DISK_SECTORS*512)
    subprocess.run(['sfdisk','--no-reread','--no-tell-kernel',disk],check=True,capture_output=True,text=True,
        input=f'label: gpt\nfirst-lba: 2048\n'
              f'start={ESP_START},size={ESP_SECTORS},type={ESP_TYPE},uuid={ESP_UUID},name="BLADEEFI"\n'
              f'start={ROOT_START},size={ROOT_SECTORS},type={APFS_TYPE},uuid={ROOT_UUID},name="GroupProbe"\n')
    esp=folder/'esp.img'
    with esp.open('xb') as f:f.truncate(ESP_SECTORS*512)
    make_esp(esp,returning.read_bytes(),collection)
    copy_sparse(esp,disk,0,ESP_START*512,ESP_SECTORS*512)
    esp.unlink()
    source=copy_sparse(SYSTEM,disk,IMAGE_ROOT_START*512,ROOT_START*512,ROOT_SECTORS*512)
    require(range_sha(disk,ROOT_START*512,ROOT_SECTORS*512)==source)
    table=json.loads(subprocess.check_output(['sfdisk','--json',disk]))['partitiontable']
    a,b=table['partitions']
    require((a['start'],a['size'],a['uuid'].upper())==(ESP_START,ESP_SECTORS,ESP_UUID))
    require((b['start'],b['size'],b['uuid'].upper())==(ROOT_START,ROOT_SECTORS,ROOT_UUID))
    return disk,source

def rehearse(disk,folder,seconds=240):
    firmware=Path('/usr/share/edk2/x64')
    shutil.copyfile(firmware/'OVMF_VARS.4m.fd',folder/'vars.fd')
    console=folder/'console.log'
    args=['qemu-system-x86_64','-machine','q35,smm=off,accel=tcg','-cpu','max,la57=off,pcid=off',
          '-m','2G','-smp','1','-nodefaults','-no-user-config','-nic','none','-display','none',
          '-no-reboot','-device','qemu-xhci,addr=0x2','-device','usb-storage,drive=boot,bootindex=1',
          '-drive',f'if=pflash,format=raw,readonly=on,file={firmware}/OVMF_CODE.4m.fd',
          '-drive',f'if=pflash,format=raw,file={folder/"vars.fd"}',
          '-drive',f'if=none,format=raw,readonly=on,id=boot,file={disk}',
          '-serial',f'file:{console}']
    with subprocess.Popen(args,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,
                          stderr=(folder/'qemu.log').open('wb')) as vm:
        try:
            deadline=time.monotonic()+seconds
            while time.monotonic()<deadline and vm.poll() is None:
                text=console.read_bytes().decode('utf-8','replace') if console.exists() else ''
                if 'Returning' in text:break
                time.sleep(1)
        finally:
            vm.terminate()
            vm.wait(5)
    text=re.sub(r'\x1b\[[0-9;]*[A-Za-z]','',console.read_bytes().decode('utf-8','replace'))
    (folder/'report.txt').write_text(text)
    return text

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rehearse',action='store_true',help='build a sparse Micron-geometry file and boot it under OVMF')
    options=parser.parse_args()
    os.umask(0o077)
    returning,entry,collection,report=build()
    print(json.dumps(report))
    if options.rehearse:
        require(shutil.disk_usage('build').free>(40<<30))
        folder=Path(tempfile.mkdtemp(dir='build',prefix='micron-ovmf-')).resolve()
        print(folder,flush=True)
        disk,source=micron_image(folder,returning,collection)
        text=rehearse(disk,folder)
        print(text[text.find('BLADE'):][:3000])
        (folder/'verified.json').write_text(json.dumps(dict(report,root_sha256=source),indent=2)+'\n')

if __name__=='__main__':main()

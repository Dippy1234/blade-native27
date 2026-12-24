"""The Surface stick (tools/surface_stage.py): build its pieces, then, with --write, put them on the BLADE stick.

--stage (default): build/surface-stage/ gets the final loader (APFS-ENTRY.EFI with the boot arguments), the 1 GiB ESP
image and the GPT. Nothing is opened but files.
--write: the one device it accepts is a USB disk of exactly 64160400896 bytes, model "Flash Drive FIT", USB 090c:1000,
not the Micron, not an NVMe; its partitions are unmounted first through UDisks. It writes the GPT, the ESP and Apple's
Recovery, reads both back, then has UDisks make the third partition FAT32 "BLADE-DATA"."""
import shutil,argparse,hashlib,json,os,struct,subprocess,sys,uuid,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import surface_stage as S
def require(condition,reason='check failed'):
    if not condition:raise SystemExit(reason)
from system_image import compile_bound_efi
from image import make_esp,make_esp_files
import pe

OUT=Path('build/surface-stage')
# Start-up speed (owner, 2026-12-21): no start-up text (-v), no service tracing or extra logs, no hold screen at shutdown.
# A crash still stops on its own screen (BLADE_STOP_ON_PANIC). Recovery does not touch Bluetooth (blade-bt=0).
RECOVERY_ARGS=(' halt_restart_timeout=10 blade-crash=1 blade-exits=1 msgbuf=1048576 dk=0 amfi_get_out_of_my_way=1'
               ' blade-bt=0 phyreadmaxus=2000000 phywritemaxus=2000000')
# macOS 27 from the internal drive (root_mount --internal): the Blade's desktop arguments (the Blade starts without -v too).
INTERNAL_ARGS=(' halt_restart_timeout=10 blade-crash=1 blade-exits=1'
               ' blade-skip=modelmanagerd,xprotectd,rapportd,IOMFB_bics_daemon,centaurid,wifiFirmwareLoader,findmylocateagent'
               ' msgbuf=1048576 dk=0 amfi_get_out_of_my_way=1 blade-setup-done=1'
               ' blade-bt=1 phyreadmaxus=2000000 phywritemaxus=2000000')
TEXT_ONLY=False        # --text-only
QUIET=True             # the Apple logo at start; tools/stick_test.py turns it off for a kernel that has never run
BASIC='EBD0A0A2-B9E5-4433-87C0-68B6B72699C7'
ESP_TYPE='C12A7328-F81F-11D2-BA4B-00A0C93EC93B'
DISK_GUID='2B1D4F3E-6C0A-4E57-9B8D-5A1E7C3F9D20'

def paired(system):
    folders=sorted(Path('build').glob('surface-mount-*'),key=lambda p:p.stat().st_mtime)
    for folder in reversed(folders):
        if not (folder/'verified.json').exists():continue
        if system=='recovery' and 'BLADE_RECOVERY' in (folder/'root_identity.h').read_text():return folder
        if system=='internal' and 'BLADE_INTERNAL_ROOT' in (folder/'binding.h').read_text():return folder
    raise SystemExit(f'no {system} build: python3 tools/root_mount.py ... --surface '+('--recovery' if system=='recovery' else '--internal RESULT'))

def gpt():
    parts=[(ESP_TYPE,S.ESP_UUID,S.ESP_START,S.ESP_SECTORS,'BLADE-EFI'),
           (S.ROOT_TYPE,S.ROOT_UUID,S.ROOT_START,S.ROOT_SECTORS,'Recovery'),
           (BASIC,S.DATA_UUID,S.DATA_START,S.DATA_SECTORS,'BLADE-DATA')]
    table=bytearray(128*128)
    for i,(kind,ident,start,count,name) in enumerate(parts):
        struct.pack_into('<16s16sQQQ72s',table,128*i,uuid.UUID(kind).bytes_le,uuid.UUID(ident).bytes_le,start,start+count-1,0,
                         name.encode('utf-16le'))
    last=S.DISK_SECTORS-1
    def header(mine,other,entries):
        h=bytearray(92)
        struct.pack_into('<8sIIIIQQQQ16sQIII',h,0,b'EFI PART',0x10000,92,0,0,mine,other,34,last-33,uuid.UUID(DISK_GUID).bytes_le,
                         entries,128,128,zlib.crc32(table))
        struct.pack_into('<I',h,16,zlib.crc32(h))
        return bytes(h)+bytes(420)
    mbr=bytearray(512)
    struct.pack_into('<B3sB3sII',mbr,446,0,b'\x00\x02\x00',0xee,b'\xff\xff\xff',1,min(last,0xffffffff))
    mbr[510:512]=b'\x55\xaa'
    primary=bytes(mbr)+header(1,last,2)+bytes(table)
    backup=bytes(table)+header(last,1,last-32)
    require(len(primary)==34*512 and len(backup)==33*512)
    return primary,backup

RECOVERY=OUT/'recovery.raw'          # Apple's Recovery partition with the one change below (made by stage)
BUTTON_APP='/Volumes/BLADE-DATA/blade27/Install macOS 27.app'

def recovery_button():
    """Recovery's main window lists its buttons in one plist (stored once, uncompressed, in the BaseSystem). Its first
    entry, Restore from Time Machine, becomes Install macOS 27 (the app on BLADE-DATA): the same number of bytes, so
    no file or volume structure changes. Returns (offset in the partition, old bytes, new bytes)."""
    with open(S.BASESYSTEM,'rb') as f:
        f.seek(S.BASESYSTEM_START*512);part=f.read(S.ROOT_SECTORS*512)
    old=(b'\t\t<dict>\n\t\t\t<key>BundlePath</key>\n\t\t\t<string>/System/Installation/CDIS/Time Machine System Restore.app</string>\n'
         b'\t\t\t<key>DescriptionKey</key>\n\t\t\t<string>If you have backup of your system that you want to restore.</string>\n'
         b'\t\t\t<key>Path</key>\n\t\t\t<string>/System/Installation/CDIS/Time Machine System Restore.app/Contents/MacOS/Time Machine System Restore</string>\n'
         b'\t\t\t<key>TitleKey</key>\n\t\t\t<string>Restore from Time Machine</string>\n\t\t</dict>')
    require(part.count(old)==1,'Recovery button list not found exactly once')
    at=part.index(old)
    require(part.rfind(b'<key>Buttons</key>',0,at)>at-200,'not the Buttons list')
    new=(f'\t\t<dict>\n\t\t\t<key>BundlePath</key>\n\t\t\t<string>{BUTTON_APP}</string>\n'
         f'\t\t\t<key>DescriptionKey</key>\n\t\t\t<string>Erase this Surface and install macOS 27 from the USB stick.</string>\n'
         f'\t\t\t<key>Path</key>\n\t\t\t<string>{BUTTON_APP}/Contents/MacOS/Install macOS 27</string>\n'
         f'\t\t\t<key>TitleKey</key>\n\t\t\t<string>Install macOS 27</string>\n').encode()
    require(len(new)+len(b'\t\t</dict>')<=len(old),'button entry too long')
    new+=b' '*(len(old)-len(new)-len(b'\t\t</dict>'))+b'\t\t</dict>'
    return at,old,new

def make_recovery():
    at,old,new=recovery_button()
    with open(S.BASESYSTEM,'rb') as f:
        f.seek(S.BASESYSTEM_START*512);part=bytearray(f.read(S.ROOT_SECTORS*512))
    part[at:at+len(old)]=new
    tmp=RECOVERY.with_suffix('.part');tmp.write_bytes(part);tmp.replace(RECOVERY)
    return dict(recovery_sha256=hashlib.sha256(part).hexdigest(),button_offset=at)

def loader(system,folder=None,args=None,flat=None):
    """One system's loader and kernel file: (loader bytes, kernel bytes, kernel build folder, layout)."""
    folder=folder or paired(system)
    args=args or (RECOVERY_ARGS if system=='recovery' else INTERNAL_ARGS)
    if system=='internal' and TEXT_ONLY:
        # Diagnosis: no login-screen graphics, and the start-up text, so it stays on screen to the end.
        args=' -v'+args.replace(' blade-skip=modelmanagerd,',' blade-skip=WindowServer,loginwindow,modelmanagerd,')
    work=OUT/system
    work.mkdir(parents=True,exist_ok=True)
    for name in ('binding.h','range.h','transition.obj'):(work/name).write_bytes((folder/name).read_bytes())
    meta=json.loads((folder/'kernel.json').read_text())
    layout=json.loads((folder/'collection/layout.json').read_text())
    flat=flat or ('RECOVERY.BIN' if system=='recovery' else 'FLAT.BIN')
    quiet=[]
    if system=='internal' and QUIET and not TEXT_ONLY:            # the Apple logo; the text only in the menu's Diagnose Mode (efi/quiet.h)
        import logo_art
        logo_art.build(work);quiet=['-DBLADE_QUIET',f'-I{work}']
    entry=compile_bound_efi(work,work/'binding.h',work/'range.h',
        [*quiet,'-DBLADE_ACPI_SNAPSHOT','-DBLADE_COLLECTION_ENTRY','-DBLADE_VISIBLE','-DBLADE_STOP_ON_PANIC','-DBLADE_SURFACE',
         f'-DBLADE_ENTRY={meta["rip"]-layout["base"]+0x100000}','-DBLADE_EXTRA_ARGS="'+args.replace('\\','\\\\')+'"',
         f'-DBLADE_FLAT_PATH=L"\\\\EFI\\\\BLADE27\\\\{flat}"'],
        name='APFS-ENTRY',objects=[work/'transition.obj'],image_base=0x10000000)
    data=entry.read_bytes()
    pe.verify(data)
    require(args.encode() in data and f'\\EFI\\BLADE27\\{flat}'.encode('utf-16le') in data)
    if system=='recovery':
        require(S.ROOT_UUID.encode() in data and 'Apple Recovery on the Surface'.encode('utf-16le') in data)
    else:
        result=dict(l.split('=',1) for l in Path('build/surface-install/result.txt').read_text().split() if '=' in l)
        require(result['partition_uuid'].upper().encode() in data)
        require("macOS 27 from the Surface's internal drive".encode('utf-16le') in data)
    payload=(folder/'collection/zero-slide.bin').read_bytes()
    require(hashlib.sha256(payload).hexdigest()==layout['sha256'])
    return data,payload,folder,layout,args

PICKER=OUT/'picker'
def picker():
    """EFI/BOOT/BOOTX64.EFI: efi/picker.c with its pictures (tools/picker_art.py)."""
    import picker_art
    PICKER.mkdir(parents=True,exist_ok=True)
    picker_art.build(PICKER)
    obj=PICKER/'picker.obj';binary=PICKER/'PICKER.EFI'
    subprocess.run(['clang',f'-I{PICKER}','--target=x86_64-pc-windows-msvc','-Wall','-Wextra','-Werror','-O2','-ffreestanding',
                    '-fno-builtin','-fshort-wchar','-fno-stack-protector','-mno-red-zone','-c','efi/picker.c','-o',obj],check=True)
    subprocess.run(['lld-link','/timestamp:0','/nodefaultlib','/machine:x64','/subsystem:efi_application','/entry:efi_main',
                    '/out:'+str(binary),obj],check=True)
    data=binary.read_bytes()
    pe.verify(data)
    return data

def stage():
    """The stick's boot partition: the picker, then macOS's and Recovery's loaders, each with its kernel file."""
    OUT.mkdir(exist_ok=True)
    chooser=picker()
    mac,flat,mac_folder,mac_layout,mac_args=loader('internal')
    rec,rec_flat,rec_folder,rec_layout,rec_args=loader('recovery')
    # The same picker, macOS loader and kernel for the Surface's own EFI partition (install27.sh --startup / --grow).
    result=dict(l.split('=',1) for l in Path('build/surface-install/result.txt').read_text().split() if '=' in l)
    start=OUT/'startup'
    if start.exists():shutil.rmtree(start)
    for name,blob in (('EFI/BOOT/BOOTX64.EFI',chooser),('EFI/BLADE27/MAC.EFI',mac),('EFI/BLADE27/FLAT.BIN',flat)):
        (start/name).parent.mkdir(parents=True,exist_ok=True);(start/name).write_bytes(blob)
    (start/'startup.json').write_text(json.dumps(dict(kernel_build=mac_folder.name,partition_uuid=result['partition_uuid'].upper(),
        picker_sha256=hashlib.sha256(chooser).hexdigest(),loader_sha256=hashlib.sha256(mac).hexdigest(),flat_sha256=mac_layout['sha256'],
        loader_bytes=len(mac),flat_bytes=len(flat)),indent=2)+'\n')
    esp=OUT/'esp.img'
    if esp.exists():esp.unlink()
    with esp.open('xb') as f:f.truncate(S.ESP_SECTORS*512)
    make_esp_files(esp,[('EFI/BOOT/BOOTX64.EFI',chooser),('EFI/BLADE27/MAC.EFI',mac),('EFI/BLADE27/RECOVERY.EFI',rec),
                        ('EFI/BLADE27/FLAT.BIN',flat),('EFI/BLADE27/RECOVERY.BIN',rec_flat)],label='BLADE-EFI')
    primary,backup=gpt()
    (OUT/'gpt-primary.bin').write_bytes(primary);(OUT/'gpt-backup.bin').write_bytes(backup)
    with open(S.BASESYSTEM,'rb') as f:
        f.seek(S.BASESYSTEM_START*512);head=f.read(4096)
    require(head[1024:1026]==b'H+')
    button=make_recovery()
    report=dict(picker_sha256=hashlib.sha256(chooser).hexdigest(),mac_build=mac_folder.name,mac_sha256=hashlib.sha256(mac).hexdigest(),
                recovery_build=rec_folder.name,recovery_sha256_loader=hashlib.sha256(rec).hexdigest(),
                esp_sha256=hashlib.sha256(esp.read_bytes()).hexdigest(),mac_args=mac_args,recovery_args=rec_args,**button)
    (OUT/'stage.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    return report

def find_stick():
    rows=json.loads(subprocess.check_output(['lsblk','-J','-b','-d','-o','NAME,SIZE,TRAN,MODEL,TYPE']))['blockdevices']
    found=[]
    for r in rows:
        if r['type']!='disk' or r['name'].startswith('nvme') or r['tran']!='usb':continue
        props=dict(l.split('=',1) for l in subprocess.check_output(['udevadm','info','-q','property','-n','/dev/'+r['name']],text=True).splitlines() if '=' in l)
        if int(r['size'])==S.DISK_BYTES and (r['model'] or '').strip()=='Flash Drive FIT' and \
           props.get('ID_VENDOR_ID')=='090c' and props.get('ID_MODEL_ID')=='1000':
            found.append(r['name'])
    require(len(found)==1,f'expected exactly one BLADE stick, found {found}')
    return found[0]

def write(name,boot_only=False):
    from gi.repository import Gio,GLib
    bus=Gio.bus_get_sync(Gio.BusType.SYSTEM,None)
    svc='org.freedesktop.UDisks2';base='/org/freedesktop/UDisks2/block_devices/'
    for part in json.loads(subprocess.check_output(['lsblk','-J','-o','NAME,MOUNTPOINTS','/dev/'+name]))['blockdevices'][0].get('children',[]):
        if any(part.get('mountpoints') or []):
            bus.call_sync(svc,base+part['name'],svc+'.Filesystem','Unmount',GLib.Variant('(a{sv})',({},)),None,0,120000,None)
    result,fds=bus.call_with_unix_fd_list_sync(svc,base+name,svc+'.Block','OpenDevice',GLib.Variant('(sa{sv})',('rw',{})),
                                               GLib.VariantType.new('(h)'),0,120000,None,None)
    fd=fds.get(result.unpack()[0])
    require(os.fstat(fd).st_rdev==os.stat('/dev/'+name).st_rdev,'opened the wrong device')
    require(os.lseek(fd,0,os.SEEK_END)==S.DISK_BYTES,'size differs')
    def put(at,data):
        view=memoryview(data)
        while view:
            n=os.pwrite(fd,view,at);require(n>0,'write failed');view,at=view[n:],at+n
    def get(at,size):
        out=bytearray()
        while len(out)<size:
            part=os.pread(fd,min(16<<20,size-len(out)),at+len(out));require(part,'read failed');out+=part
        return bytes(out)
    primary,backup=gpt()
    esp=(OUT/'esp.img').read_bytes()
    if boot_only:
        # The stick must already hold this exact layout and Recovery (checked by reading); only changed 1 MiB blocks
        # of the boot partition are written. BLADE-DATA is left as it is.
        require(get(0,len(primary))==primary and get(512*(S.DISK_SECTORS-33),len(backup))==backup,
                'the stick has a different partition table: run a full --write')
        print('checking Recovery on the stick (read only)',flush=True)
        want=hashlib.sha256();have=hashlib.sha256();diff=[]
        with open(RECOVERY,'rb') as f:
            f.seek(0);done=0;total=S.ROOT_SECTORS*512
            while done<total:
                chunk=f.read(min(16<<20,total-done));require(chunk,'short Recovery image');want.update(chunk)
                there=get(S.ROOT_START*512+done,len(chunk));have.update(there)
                if there!=chunk:
                    for b in range(0,len(chunk),4096):
                        if there[b:b+4096]!=chunk[b:b+4096]:diff.append((done+b)//4096)
                done+=len(chunk)
        if diff:
            # e.g. the Surface's own macOS indexed the stick (Spotlight, fseventsd) on 2026-12-21: put those blocks back.
            print(f'Recovery differs in {len(diff)} 4 KiB blocks; first: {diff[:24]}',flush=True)
            first=diff[0]*4096
            with open(RECOVERY,'rb') as f:
                f.seek(first);old=f.read(4096)
            new=get(S.ROOT_START*512+first,4096)
            bytes_=[i for i in range(4096) if old[i]!=new[i]]
            print(f'block {diff[0]}: {len(bytes_)} bytes differ at offsets {bytes_[:32]}',flush=True)
            print('image :',old[bytes_[0]&~15:(bytes_[0]&~15)+64].hex(),flush=True)
            print('stick :',new[bytes_[0]&~15:(bytes_[0]&~15)+64].hex(),flush=True)
        if diff:
            # macOS 27 on the Surface mounts this partition and writes to it (5143 blocks, 2026-12-21): up to 1 GiB is put back
            # block by block, and the whole partition is checked afterwards.
            require(len(diff)<=262144,'Recovery on the stick differs in too many places: run a full --write')
            with open(RECOVERY,'rb') as f:
                for b in diff:
                    f.seek(b*4096);put(S.ROOT_START*512+b*4096,f.read(4096))
            os.fsync(fd)
            os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
            have=hashlib.sha256()
            for at in range(0,S.ROOT_SECTORS*512,16<<20):have.update(get(S.ROOT_START*512+at,min(16<<20,S.ROOT_SECTORS*512-at)))
            print(f'restored {len(diff)} Recovery blocks',flush=True)
        require(have.hexdigest()==want.hexdigest(),'Recovery readback differs after the repair: run a full --write')
        block=1<<20;changed=0
        for at in range(0,len(esp),block):
            new=esp[at:at+block]
            if get(S.ESP_START*512+at,len(new))!=new:
                put(S.ESP_START*512+at,new);changed+=1
        print(f'boot partition: {changed} of {len(esp)//block} MiB blocks changed',flush=True)
        os.fsync(fd)
        os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
        require(hashlib.sha256(get(S.ESP_START*512,len(esp))).hexdigest()==hashlib.sha256(esp).hexdigest(),'boot partition readback differs')
        os.close(fd)
        print(json.dumps(dict(device=name,mode='boot-only',changed_mib=changed,recovery_sha256=have.hexdigest(),
                              esp_sha256=hashlib.sha256(esp).hexdigest(),verified=True)))
        return
    put(0,bytes(1<<20));put(S.DISK_BYTES-(1<<20),bytes(1<<20))
    print('writing the boot partition (1 GiB)',flush=True);put(S.ESP_START*512,esp)
    print("writing Apple's Recovery (2.5 GB)",flush=True)
    h=hashlib.sha256()
    with open(RECOVERY,'rb') as f:
        f.seek(0);done=0;total=S.ROOT_SECTORS*512
        while done<total:
            chunk=f.read(min(16<<20,total-done));require(chunk,'short Recovery image')
            h.update(chunk);put(S.ROOT_START*512+done,chunk);done+=len(chunk)
    put(512*(S.DISK_SECTORS-33),backup);put(0,primary)
    os.fsync(fd)
    os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
    print('reading back',flush=True)
    require(get(0,len(primary))==primary and get(512*(S.DISK_SECTORS-33),len(backup))==backup,'GPT readback differs')
    require(hashlib.sha256(get(S.ESP_START*512,len(esp))).hexdigest()==hashlib.sha256(esp).hexdigest(),'boot partition readback differs')
    back=hashlib.sha256()
    for at in range(0,S.ROOT_SECTORS*512,16<<20):back.update(get(S.ROOT_START*512+at,min(16<<20,S.ROOT_SECTORS*512-at)))
    require(back.hexdigest()==h.hexdigest(),'Recovery readback differs')
    os.close(fd)
    bus.call_sync(svc,base+name,svc+'.Block','Rescan',GLib.Variant('(a{sv})',({},)),None,0,120000,None)
    subprocess.run(['udevadm','settle'],check=False)
    data=name+'3'
    import time
    for _ in range(40):            # the new partition takes a moment to appear
        if os.path.exists('/dev/'+data):break
        time.sleep(0.5)
    time.sleep(2)
    bus.call_sync(svc,base+data,svc+'.Block','Format',GLib.Variant('(sa{sv})',('vfat',{'label':GLib.Variant('s','BLADE-DATA')})),
                  None,0,600000,None)
    print(json.dumps(dict(device=name,recovery_sha256=h.hexdigest(),esp_sha256=hashlib.sha256(esp).hexdigest(),verified=True)))

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--write',action='store_true')
    ap.add_argument('--boot-only',action='store_true',help='with --write: only the changed blocks of the boot partition')
    ap.add_argument('--text-only',action='store_true',help='macOS without WindowServer and loginwindow, with start-up text (diagnosis)')
    a=ap.parse_args()
    TEXT_ONLY=a.text_only
    if a.boot_only and not a.write:ap.error('--boot-only needs --write')
    stage()
    if a.write:write(find_stick(),a.boot_only)

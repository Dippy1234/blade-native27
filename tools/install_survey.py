"""Interactive, unprivileged installation of the returning diagnostics."""
import hashlib,json,os,shutil,stat,subprocess,tempfile
from pathlib import Path
from datetime import datetime,timezone

PROJECT=Path(__file__).resolve().parents[1]
BUILT=PROJECT/'build/EFI/BOOT/BOOTX64.EFI'
EXPECTED='2ebad33adaa501b0c6df4e6ece27eebe5bbcf2958b020c5bf5a0720d01190eb0'
SOURCE=PROJECT/'private/confirmed-surveys'/EXPECTED/'BOOTX64.EFI'
STAGING='4fbef0472cabcb29729c79631e3bc0e50e5f63f5187b3967fb3ba5f178d737b3'
STAGE_SOURCE=PROJECT/'private/confirmed-surveys'/STAGING/'BOOTX64.EFI'
MAPPING='5378b55d4d9a03f746cc2e73c2b175f80894da04b5c9c88ba0e1215abde8b7f2'
MAP_SOURCE=PROJECT/'private/confirmed-surveys'/MAPPING/'BOOTX64.EFI'
PCI='c488096a21752f7637526546b9a2455793c63bb2a55abfc9e71b685b37464bd1'
PCI_SOURCE=PROJECT/'private/confirmed-surveys'/PCI/'BOOTX64.EFI'
RESERVE='f9a4d36b9f11334391ee0f0bed59b5864a063ea7ccd2df4b2e4fa133c4d0f72a'
RESERVE_SOURCE=PROJECT/'private/confirmed-surveys'/RESERVE/'BOOTX64.EFI'
ISOLATE='123b8eb17f714a7ca2fdbb2b7bf7e327da6d43142a18eda48219f49f23ec6af0'
ISOLATE_SOURCE=PROJECT/'private/confirmed-surveys'/ISOLATE/'BOOTX64.EFI'
MICRON='f6e66d63f55b2e5d9875067b2d04316c47b61c3cf4a6eb443b55de5aa6abed29'
PREVIOUS={STAGING:(EXPECTED,MAPPING),MAPPING:(STAGING,PCI),PCI:(MAPPING,RESERVE),RESERVE:(PCI,ISOLATE),
          ISOLATE:(RESERVE,MICRON),MICRON:(ISOLATE,)}
IDENTITY='8d9da266ac9af7c37cc0d20beda7c8671f28add4d9ca882e3903ca3589480377'
ESP='c12a7328-f81f-11d2-ba4b-00a0c93ec93b'

def require(condition,reason):
    if not condition:raise RuntimeError(reason)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def stage():
    blob=BUILT.read_bytes()
    require(digest(blob)==EXPECTED,'Build differs from approved diagnostic. Previous copy preserved.')
    SOURCE.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    if SOURCE.exists() and SOURCE.read_bytes()==blob:return
    with tempfile.NamedTemporaryFile(dir=SOURCE.parent,delete=False) as tmp:
        tmp.write(blob)
    os.replace(tmp.name,SOURCE)
    require(SOURCE.read_bytes()==blob,'Staged diagnostic verification failed.')

def command(*args):
    return subprocess.check_output(args,text=True,stderr=subprocess.STDOUT).strip()

def validate(disk,part):
    require(disk['type']=='disk' and disk['tran']=='usb' and disk['size']==512110190592
            and disk['model'].strip()=='400_MTFDKBK5' and not disk['ro'],
            'Expected the external 512 GB Micron. No changes made.')
    require(part['type']=='part' and part['pkname']==disk['name'] and not part['ro']
            and part['size']==1073741824 and part['label']=='BLADEEFI' and part['fstype']=='vfat'
            and (part['parttype'] or '').lower()==ESP and not part.get('children'),
            'The BLADEEFI partition layout differs from the expected 1 GiB EFI partition.')

def identify():
    links=Path('/dev/disk/by-id')
    hits=[p for p in links.glob('usb-*') if digest(os.fsencode(p.name))==IDENTITY]
    require(len(hits)==1,'Connect the original 512 GB Micron USB drive and try again.')
    link=hits[0]
    partlink=link.with_name(link.name+'-part1')
    device=link.resolve(strict=True)
    node=partlink.resolve(strict=True)
    require(device.is_block_device() and node.is_block_device(),'Expected USB block devices.')
    rows=json.loads(command('/usr/bin/lsblk','-Jb','-o',
        'NAME,PKNAME,TYPE,SIZE,MODEL,TRAN,LABEL,FSTYPE,PARTTYPE,PARTUUID,RO,MOUNTPOINTS',str(device)))['blockdevices']
    require(len(rows)==1 and rows[0]['name']==device.name,'Unexpected disk identity.')
    disk=rows[0]
    parts=disk.get('children',[])
    # Partition 2 may only be the planned macOS system partition (docs/micron-plan.md).
    if len(parts)==2:
        extra=parts[1]
        require((extra.get('partuuid') or '').upper()==SYSTEM_PARTUUID and
                (extra.get('parttype') or '').upper()==SYSTEM_TYPE and not any(extra['mountpoints'] or []),
                'Unexpected partition layout.')
        parts=parts[:1]
    require(len(parts)==1 and parts[0]['name']==node.name,'Unexpected partition layout.')
    part=parts[0]
    validate(disk,part)
    for p in (device,node):
        require(not list((Path('/sys/class/block')/p.name/'holders').iterdir()),'Drive is in use by a storage mapping.')
    mounts=[Path(m) for m in part['mountpoints'] if m]
    require(len(mounts)<=1,'Multiple mount points found.')
    if not mounts:return partlink,None
    root=mounts[0]
    require(root.is_absolute() and root.resolve()==root and root.is_mount()
            and root.stat().st_dev==node.stat().st_rdev and root not in (Path('/'),Path('/boot'),Path('/efi'),Path('/boot/efi'))
            and str(root).startswith(('/run/media/','/media/','/mnt/')),
            'Mount the Micron through your file manager and try again.')
    return partlink,root

def snapshot(root):
    files={}
    for p in root.rglob('*'):
        info=p.lstat()
        require(info.st_dev==root.stat().st_dev and (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode)),
                'Unexpected link or nested filesystem in the EFI folder.')
        value=None
        if stat.S_ISREG(info.st_mode):
            with p.open('rb') as f:value=hashlib.file_digest(f,'sha256').hexdigest()
        files[p.relative_to(root)]=value
    return files

def deploy(root,backup_dir,blob,recheck,expected=EXPECTED,prior=EXPECTED):
    require(expected in (EXPECTED,*PREVIOUS) and digest(blob)==expected,'Diagnostic checksum mismatch.')
    efi=root/'EFI'
    dest=efi/'BOOT/BOOTX64.EFI'
    require(not any(p.is_symlink() for p in (efi,dest.parent,dest)),'Unexpected link in EFI path.')
    if dest.is_file() and dest.read_bytes()==blob:return 'The verified diagnostic is already installed.'
    backup=None
    if efi.exists():
        before=snapshot(efi)
        backup_dir.mkdir(mode=0o700,parents=True,exist_ok=True)
        backup=Path(tempfile.mkdtemp(prefix='BLADEEFI-',dir=backup_dir))/'EFI'
        shutil.copytree(efi,backup,copy_function=shutil.copyfile)
        require(snapshot(backup)==before==snapshot(efi),'Backup verification failed. Copy cancelled.')
    recheck()
    dest.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False,prefix='survey-',suffix='.tmp') as f:
        tmp=Path(f.name)
        f.write(blob)
        f.flush()
        os.fsync(f.fileno())
    try:
        require(tmp.read_bytes()==blob,'Temporary file verification failed.')
        recheck()
        if expected in PREVIOUS:
            allowed=PREVIOUS[expected]
            require(prior in allowed,'Unexpected prior diagnostic.')
            require(backup and before.get(Path('BOOT/BOOTX64.EFI'))==prior
                    and digest(dest.read_bytes())==prior,'Working survey changed. Copy cancelled.')
        os.replace(tmp,dest)
        require(dest.read_bytes()==blob,'Readback failed. Check your local backup before booting.')
    finally:
        tmp.unlink(missing_ok=True)
    recheck()
    require(dest.read_bytes()==blob,'Final verification failed.')
    try:
        backup_dir.mkdir(mode=0o700,parents=True,exist_ok=True)
        receipt=backup.parent if backup else Path(tempfile.mkdtemp(prefix='BLADEEFI-',dir=backup_dir))
        (receipt/'verified.json').write_text(json.dumps(dict(
            utc=datetime.now(timezone.utc).isoformat(),sha256=expected,size=len(blob),
            previous=before.get(Path('BOOT/BOOTX64.EFI')) if backup else None)))
    except OSError:
        return 'Diagnostic installed and verified. Could not save the local receipt.'
    return 'Diagnostic installed and verified.'+(
        '\n\nPrevious EFI folder saved at '+str(backup) if backup else '')

PARTUUID='3dcbf6d9-fd02-45c8-9f52-99fc6b4a60b4'
SYSTEM_PARTUUID='150DABFE-BF74-4F1D-895B-19031510D09E'
SYSTEM_TYPE='7C3457EF-0000-11AA-AA11-00306543ECAC'
SIZE=1073741824

def fingerprint(link):
    node=link.resolve(strict=True)
    require(Path('/dev/disk/by-partuuid',PARTUUID).resolve(strict=True)==node,
            'BLADEEFI partition identity changed.')
    parent=Path('/sys/class/block',node.name).resolve(strict=True).parent
    return node,node.stat().st_rdev,(parent/'diskseq').read_text().strip()

def save_image(src,path,size):
    h=hashlib.sha256()
    with path.open('xb') as out:
        left=size
        while left:
            chunk=src.read(min(left,4*1024*1024))
            require(chunk,'Incomplete partition read. Repair cancelled.')
            h.update(chunk)
            out.write(chunk)
            left-=len(chunk)
        require(not src.read(1),'Unexpected partition length.')
        out.flush()
        os.fsync(out.fileno())
    with path.open('rb') as f:
        require(hashlib.file_digest(f,'sha256').digest()==h.digest(),'Backup verification failed.')
    path.with_suffix('.sha256').write_text(h.hexdigest()+'  '+path.name+'\n')

def repair(link,root,dialog):
    from gi.repository import Gio,GLib
    original=fingerprint(link)
    node,rdev,_=original
    target='512 GB Micron USB • serial ending 006D • '+str(node)+'\nBLADEEFI • 1 GiB FAT32 • partition 1'
    if not dialog(target+'\n\nClose file manager windows using the drive. Unmount and save a full local partition image before checking it. This may take a minute. No repair yet.',True,'Back up and check'):return
    require(identify()==(link,root) and fingerprint(link)==original,'Drive changed.')
    if root is not None:command('/usr/bin/udisksctl','unmount','-b',str(link))
    def guard():
        require(identify()==(link,None) and fingerprint(link)==original,'Drive changed or remounted. Stopping.')
    bus=Gio.bus_get_sync(Gio.BusType.SYSTEM,None)
    service='org.freedesktop.UDisks2'
    obj='/org/freedesktop/UDisks2/block_devices/'+node.name
    def filesystem(action):
        guard()
        result=bus.call_sync(service,obj,service+'.Filesystem',action,GLib.Variant('(a{sv})',({},)),
                             GLib.VariantType.new('(b)'),Gio.DBusCallFlags.NONE,300000,None)
        return result.unpack()[0]
    folder=PROJECT/'private/efi-backups'
    folder.mkdir(mode=0o700,parents=True,exist_ok=True)
    require(shutil.disk_usage(folder).free>SIZE*2,'Free at least 2 GiB locally before backing up.')
    image=Path(tempfile.mkdtemp(prefix='raw-',dir=folder))/'BLADEEFI.img'
    guard()
    args=GLib.Variant('(sa{sv})',('r',{'flags':GLib.Variant('i',os.O_EXCL)}))
    result,fds=bus.call_with_unix_fd_list_sync(service,obj,service+'.Block','OpenDevice',args,
        GLib.VariantType.new('(h)'),Gio.DBusCallFlags.NONE,120000,None,None)
    with os.fdopen(fds.get(result.unpack()[0]),'rb',buffering=0) as src:
        del fds
        require(os.fstat(src.fileno()).st_rdev==rdev,'Backup device mismatch.')
        guard()
        save_image(src,image,SIZE)
    report=subprocess.run(['/usr/bin/fsck.fat','-n',str(image)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    image.with_suffix('.log').write_bytes(report.stdout)
    require(report.returncode in (0,1),'Could not check the backup. Repair cancelled.')
    if filesystem('Check'):
        require(report.returncode==0,'Checks disagree. Leave the SSD unmounted.')
        dialog('The partition passed both checks. Reopen Install Blade EFI Diagnostic.')
        return
    if not dialog(target+'\n\nFAT errors detected. The last visible file was EFI/BOOT/BOOTX64.EFI. Repair may truncate or remove damaged files. No formatting or partition changes.\n\nVerified backup for recovery by restoring this partition image (includes the original errors)\n'+str(image)+'\n\nRepair only this partition?',True,'Repair BLADEEFI'):return
    require(filesystem('Repair'),'Repair failed. Leave the drive unmounted.')
    require(filesystem('Check'),'Errors remain. Leave the drive unmounted.')
    guard()
    image.with_suffix('.checked').write_text('UDisks repair and consistency check passed.\n')
    dialog('BLADEEFI repaired and checked. Reopen Install Blade EFI Diagnostic to install the 30-second test.')

def install_staging(link,root,dialog,mapping=False,pci=False,reserve=False,isolate=False):
    original=fingerprint(link)
    target='512 GB Micron USB • serial ending 006D • '+str(original[0])+'\nBLADEEFI • 1 GiB FAT32 • partition 1'
    names={EXPECTED:'30-second diagnostic',STAGING:'XNU RAM test',MAPPING:'XNU mapping test',PCI:'PCI device check',
           RESERVE:'collection memory test',ISOLATE:'isolation rehearsal',MICRON:'system partition check'}
    expected=ISOLATE if isolate else RESERVE if reserve else PCI if pci else MAPPING if mapping else STAGING
    label=names[expected]
    blob={STAGING:STAGE_SOURCE,MAPPING:MAP_SOURCE,PCI:PCI_SOURCE,RESERVE:RESERVE_SOURCE,
          ISOLATE:ISOLATE_SOURCE}[expected].read_bytes()
    require(digest(blob)==expected,'Diagnostic checksum mismatch.')
    if not dialog(target+'\n\nClose windows using this drive. Mount if needed and check the current EFI file. Installation requires separate confirmation.',True,'Check SSD'):return
    def guard(expected_root):
        require(identify()==(link,expected_root) and fingerprint(link)==original,'Device or mount changed.')
    guard(root)
    if root is None:
        command('/usr/bin/udisksctl','mount','-b',str(link))
        _,root=identify()
    require(root is not None,'Mount unavailable.')
    guard(root)
    require(not os.statvfs(root).f_flag & os.ST_RDONLY,'Read-only volume. Stop and check the filesystem.')
    dest=root/'EFI/BOOT/BOOTX64.EFI'
    require(dest.is_file() and 0<dest.stat().st_size<=32*1024*1024,
            'Unexpected current EFI. Installation cancelled.')
    current=digest(dest.read_bytes())
    require(current in names,'Unrecognized EFI. Installation cancelled.')
    require(current==expected or current in PREVIOUS[expected],
            'Unexpected diagnostic for this step. Current EFI is the '+names[current]+'.')
    if current!=expected:
        undo={EXPECTED:'Install Blade EFI Diagnostic',STAGING:'Install Blade XNU RAM Test',
              MAPPING:'Install Blade XNU Mapping Test',PCI:'Install Blade PCI Check',
              RESERVE:'Install Blade Memory Test',ISOLATE:'Install Blade Isolation Test'}[current]
        details={STAGING:'Copy XNU into RAM, verify it and release the buffer.',
                 MAPPING:'Check EFI code and stack mappings and release the XNU buffer.',
                 PCI:'Repeat the mapping test and read PCI controller status without changing it.',
                 RESERVE:'List firmware memory from 1 MiB to 0x4756000, claim it, verify a RAM pattern and release it.',
                 ISOLATE:'Detach the firmware drivers of the Arch NVMe, PCH USB, I2C and boot USB, turn off their bus mastering and that of the NVMe root port, check, then restore all of them. The keyboard stops for a moment during the test.'}[expected]
        if not dialog(target+'\n\nCurrent EFI: '+names[current]+'. Back up the EFI folder locally and replace only EFI/BOOT/BOOTX64.EFI with the '+label+'. Restore with '+undo+'.\n\n'+details+' No kernel execution, partition changes or reboot.',True,'Back up and install '+label):return
        def recheck():guard(root)
        guard(root)
        require(digest(dest.read_bytes())==current,'Original diagnostic changed.')
        result=deploy(root,PROJECT/'private/efi-backups',blob,recheck,expected,current)
    else:result=label+' already installed and verified.'
    guard(root)
    command('/usr/bin/udisksctl','unmount','-b',str(link))
    guard(None)
    capture='full screen including PCI snapshot' if pci else 'full screen including the memory list' if reserve else 'full screen including both bus master lists' if isolate else 'PASS or FAIL line'
    dialog(result+'\n\nBLADEEFI unmounted. At your next planned F12 boot, select the Micron SSD. Photograph the '+capture+' before the 30-second timer expires.')

def main():
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gtk
    def dialog(message,ask=False,button='Back up and install'):
        d=Gtk.MessageDialog(text='Blade Native 27 — EFI diagnostic',
            message_type=Gtk.MessageType.QUESTION if ask else Gtk.MessageType.INFO,
            buttons=Gtk.ButtonsType.NONE if ask else Gtk.ButtonsType.OK)
        d.format_secondary_text(message)
        if ask:
            d.add_button('Cancel',Gtk.ResponseType.CANCEL)
            d.add_button(button,Gtk.ResponseType.OK)
            d.set_default_response(Gtk.ResponseType.CANCEL)
        result=d.run()
        d.destroy()
        return result==Gtk.ResponseType.OK
    try:
        os.umask(0o077)
        require(os.geteuid()!=0,'Run this launcher as your normal desktop user.')
        blob=SOURCE.read_bytes()
        require(digest(blob)==EXPECTED,'Diagnostic checksum mismatch.')
        link,root=identify()
        import sys
        if sys.argv[1:]==['--isolate']:return install_staging(link,root,dialog,isolate=True)
        if sys.argv[1:]==['--reserve']:return install_staging(link,root,dialog,reserve=True)
        if sys.argv[1:]==['--pci']:return install_staging(link,root,dialog,pci=True)
        if sys.argv[1:]==['--mapping']:return install_staging(link,root,dialog,mapping=True)
        if sys.argv[1:]==['--staging']:return install_staging(link,root,dialog)
        if sys.argv[1:]==['--repair']:return repair(link,root,dialog)
        if root and os.statvfs(root).f_flag & os.ST_RDONLY:
            return dialog('BLADEEFI is read-only. Close this window and open Repair Blade EFI on the desktop.')
        if not dialog('512 GB Micron USB drive • BLADEEFI • 1 GiB FAT32\n\nMount if needed, back up the existing EFI folder locally and install the 30-second BLADE 27 diagnostic at EFI/BOOT/BOOTX64.EFI. This replaces that file if present. Restore it from the backup to undo the change.\n\nNo formatting, macOS installation or reboot.',True):return
        if root is None:
            require(identify()==(link,None),'Drive changed. Please try again.')
            command('/usr/bin/udisksctl','mount','-b',str(link))
            _,root=identify()
        require(root is not None,'Open BLADEEFI in the file manager and try again.')
        def recheck():
            require(identify()==(link,root),'The mount or device changed. Stopping.')
        recheck()
        require(not os.statvfs(root).f_flag & os.ST_RDONLY,'Read-only volume. Open Repair Blade EFI on the desktop.')
        dialog(deploy(root,PROJECT/'private/efi-backups',blob,recheck)+'\n\nAt the next F12 boot, select the Micron USB SSD. Look for BLADE 27 for 30 seconds. Press Esc to return.')
    except subprocess.CalledProcessError as e:
        dialog('Could not access the drive. Open BLADEEFI in your file manager and try again.\n'+e.output)
    except Exception as e:
        dialog('Stopped. '+str(e)+'\n\nCheck private/efi-backups in the project if a backup was created.')

if __name__=='__main__':main()

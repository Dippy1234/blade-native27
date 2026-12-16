"""Interactive, unprivileged installation of the returning survey only."""
import hashlib,json,os,shutil,stat,subprocess,tempfile
from pathlib import Path
from datetime import datetime,timezone

PROJECT=Path(__file__).resolve().parents[1]
BUILT=PROJECT/'build/EFI/BOOT/BOOTX64.EFI'
EXPECTED='2ebad33adaa501b0c6df4e6ece27eebe5bbcf2958b020c5bf5a0720d01190eb0'
SOURCE=PROJECT/'private/confirmed-surveys'/EXPECTED/'BOOTX64.EFI'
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
        'NAME,PKNAME,TYPE,SIZE,MODEL,TRAN,LABEL,FSTYPE,PARTTYPE,RO,MOUNTPOINTS',str(device)))['blockdevices']
    require(len(rows)==1 and rows[0]['name']==device.name,'Unexpected disk identity.')
    disk=rows[0]
    parts=disk.get('children',[])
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

def deploy(root,backup_dir,blob,recheck):
    require(digest(blob)==EXPECTED,'Diagnostic checksum mismatch.')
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
            utc=datetime.now(timezone.utc).isoformat(),sha256=EXPECTED,size=len(blob),
            previous=before.get(Path('BOOT/BOOTX64.EFI')) if backup else None)))
    except OSError:
        return 'Diagnostic installed and verified. Could not save the local receipt.'
    return 'Diagnostic installed and verified.'+(
        '\n\nPrevious EFI folder saved at '+str(backup) if backup else '')

def main():
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gtk
    def dialog(message,ask=False):
        d=Gtk.MessageDialog(text='Blade Native 27 — EFI diagnostic',
            message_type=Gtk.MessageType.QUESTION if ask else Gtk.MessageType.INFO,
            buttons=Gtk.ButtonsType.NONE if ask else Gtk.ButtonsType.OK)
        d.format_secondary_text(message)
        if ask:
            d.add_button('Cancel',Gtk.ResponseType.CANCEL)
            d.add_button('Back up and install',Gtk.ResponseType.OK)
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
        if not dialog('512 GB Micron USB drive • BLADEEFI • 1 GiB FAT32\n\nMount if needed, back up the existing EFI folder locally and install the 30-second BLADE 27 diagnostic at EFI/BOOT/BOOTX64.EFI. This replaces that file if present. Restore it from the backup to undo the change.\n\nNo formatting, macOS installation or reboot.',True):return
        if root is None:
            require(identify()==(link,None),'Drive changed. Please try again.')
            command('/usr/bin/udisksctl','mount','-b',str(link))
            _,root=identify()
        require(root is not None,'Open BLADEEFI in the file manager and try again.')
        def recheck():
            require(identify()==(link,root),'The mount or device changed. Stopping.')
        recheck()
        dialog(deploy(root,PROJECT/'private/efi-backups',blob,recheck)+'\n\nAt the next F12 boot, select the Micron USB SSD. Look for BLADE 27 for 30 seconds. Press Esc to return.')
    except subprocess.CalledProcessError as e:
        dialog('Could not access the drive. Open BLADEEFI in your file manager and try again.\n'+e.output)
    except Exception as e:
        dialog('Stopped. '+str(e)+'\n\nCheck private/efi-backups in the project if a backup was created.')

if __name__=='__main__':main()

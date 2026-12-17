"""Add the 26B131 APFS system partition to the Micron (docs/micron-plan.md).

Runs as the desktop user through UDisks. Additive: partition 1 (BLADEEFI) is
kept, partition 2 is created in free space, filled byte for byte from the
private image, read back from the device and compared. --check changes nothing.
"""
import hashlib,json,mmap,os,shutil,subprocess,sys,tempfile,time
from datetime import datetime,timezone
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent))
import install_survey as survey
from micron_stage import (ESP_START,ESP_SECTORS,ESP_UUID,ROOT_START,ROOT_SECTORS,ROOT_UUID,
                          APFS_TYPE,IMAGE_ROOT_START,DISK_SECTORS)

PROJECT=Path(__file__).resolve().parents[1]
SYSTEM=PROJECT/'build/system-26B131-group-enmkzpgz/disk.img'
STAGE=PROJECT/'build/micron-stage'
CHUNK=4<<20
STEP=256<<20   # progress and cache-drop interval
LOG=PROJECT/'private/micron-install.log'
ROOT_BYTES=ROOT_SECTORS*512

def require(ok,reason):
    if not ok:raise RuntimeError(reason)

def sysfs(name,field):
    return int(Path('/sys/class/block',name,field).read_text())

def state():
    """Identify the Micron and classify its layout. No writes."""
    links=Path('/dev/disk/by-id')
    hits=[p for p in links.glob('usb-*') if '-part' not in p.name and
          survey.digest(os.fsencode(p.name))==survey.IDENTITY]
    require(len(hits)==1,'Connect the original 512 GB Micron USB drive and try again.')
    device=hits[0].resolve(strict=True)
    require(device.is_block_device(),'Expected a USB block device.')
    rows=json.loads(subprocess.check_output(['/usr/bin/lsblk','-Jb','-o',
        'NAME,PKNAME,TYPE,SIZE,MODEL,TRAN,LABEL,FSTYPE,PARTTYPE,PARTUUID,RO,MOUNTPOINTS',str(device)],
        text=True))['blockdevices']
    require(len(rows)==1,'Unexpected disk identity.')
    disk=rows[0]
    require(disk['type']=='disk' and disk['tran']=='usb' and disk['size']==DISK_SECTORS*512 and
            disk['model'].strip()=='400_MTFDKBK5' and not disk['ro'],'Expected the external 512 GB Micron.')
    parts=disk.get('children',[])
    require(parts and len(parts)<=2,'Unexpected partition layout. No changes made.')
    p1=parts[0]
    require(p1['label']=='BLADEEFI' and p1['fstype']=='vfat' and (p1['partuuid'] or '').upper()==ESP_UUID and
            sysfs(p1['name'],'start')==ESP_START and sysfs(p1['name'],'size')==ESP_SECTORS,
            'BLADEEFI differs from the planned layout. No changes made.')
    for name in [device.name]+[p['name'] for p in parts]:
        require(not list(Path('/sys/class/block',name,'holders').iterdir()),'Drive is in use by a storage mapping.')
    if len(parts)==1:return device,p1,None
    p2=parts[1]
    require((p2['partuuid'] or '').upper()==ROOT_UUID and (p2['parttype'] or '').upper()==APFS_TYPE and
            sysfs(p2['name'],'start')==ROOT_START and sysfs(p2['name'],'size')==ROOT_SECTORS and
            not any(p2['mountpoints'] or []),'Partition 2 is not the planned APFS partition. No changes made.')
    return device,p1,p2

def source_hash(progress=lambda n:None):
    h=hashlib.sha256()
    with SYSTEM.open('rb') as f:
        f.seek(IMAGE_ROOT_START*512)
        done=0
        while done<ROOT_BYTES:
            data=f.read(min(CHUNK,ROOT_BYTES-done))
            require(data,'Short system image.')
            h.update(data);done+=len(data)
            if done%STEP<CHUNK:
                os.posix_fadvise(f.fileno(),0,0,os.POSIX_FADV_DONTNEED)
                progress(done)
    return h.hexdigest()

def expected_hash():
    found=sorted(PROJECT.glob('build/micron-ovmf-*/verified.json'),key=lambda p:p.stat().st_mtime)
    require(found,'Run python3 tools/micron_stage.py --rehearse first.')
    record=json.loads(found[-1].read_text())
    stage=json.loads((STAGE/'build.json').read_text())
    require(record['returning_sha256']==stage['returning_sha256'],'Rehearsal is older than the current build.')
    return record['root_sha256'],stage

def bus():
    from gi.repository import Gio
    return Gio.bus_get_sync(Gio.BusType.SYSTEM,None)

SERVICE='org.freedesktop.UDisks2'

def call(conn,path,iface,method,args,reply,timeout=600000):
    from gi.repository import Gio,GLib
    return conn.call_sync(SERVICE,path,SERVICE+'.'+iface,method,args,
                          GLib.VariantType.new(reply) if reply else None,Gio.DBusCallFlags.NONE,timeout,None)

def create_partition(conn,device):
    from gi.repository import GLib
    path='/org/freedesktop/UDisks2/block_devices/'+device.name
    result=call(conn,path,'PartitionTable','CreatePartition',
        GLib.Variant('(ttssa{sv})',(ROOT_START*512,ROOT_BYTES,APFS_TYPE.lower(),'GroupProbe',{})),'(o)')
    created=result.unpack()[0]
    call(conn,created,'Partition','SetUUID',GLib.Variant('(sa{sv})',(ROOT_UUID.lower(),{})),None)
    subprocess.run(['/usr/bin/udevadm','settle','--timeout=30'],check=False)
    return created

def open_partition(conn,node,mode,flags):
    from gi.repository import GLib
    path='/org/freedesktop/UDisks2/block_devices/'+node.name
    args=GLib.Variant('(sa{sv})',(mode,{'flags':GLib.Variant('i',flags)}))
    result,fds=conn.call_with_unix_fd_list_sync(SERVICE,path,SERVICE+'.Block','OpenDevice',args,
        GLib.VariantType.new('(h)'),0,600000,None,None)
    fd=fds.get(result.unpack()[0])
    require(os.fstat(fd).st_rdev==node.stat().st_rdev,'Opened the wrong device.')
    require(os.lseek(fd,0,os.SEEK_END)==ROOT_BYTES,'Partition size differs.')
    os.lseek(fd,0,os.SEEK_SET)
    return fd

def write_root(fd,progress):
    h=hashlib.sha256()
    with SYSTEM.open('rb') as f:
        f.seek(IMAGE_ROOT_START*512)
        done=0
        while done<ROOT_BYTES:
            data=f.read(min(CHUNK,ROOT_BYTES-done))
            require(data,'Short system image.')
            h.update(data)
            view=memoryview(data)
            while view:
                n=os.write(fd,view)
                require(n>0,'Write failed.')
                view=view[n:]
            done+=len(data)
            if done%STEP<CHUNK:progress(done)
    os.fsync(fd)
    os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
    return h.hexdigest()

def read_root(fd,progress):
    h=hashlib.sha256()
    buf=mmap.mmap(-1,CHUNK)
    done=0
    while done<ROOT_BYTES:
        n=os.preadv(fd,[memoryview(buf)[:min(CHUNK,ROOT_BYTES-done)]],done)
        require(n>0 and n%512==0,'Read failed.')
        h.update(memoryview(buf)[:n])
        done+=n
        if done%STEP<CHUNK:progress(done)
    return h.hexdigest()

def esp_files(link,stage,dialog):
    """Back up EFI, add EFI/BLADE27/FLAT.BIN and install the bound returning EFI."""
    returning=STAGE/'BOOTX64.EFI'
    flat=PROJECT/'build/root-mount-5vq5t5su/collection/zero-slide.bin'
    blob=returning.read_bytes()
    require(survey.digest(blob)==stage['returning_sha256']==survey.MICRON,'Bound EFI differs from the build.')
    require(survey.digest(flat.read_bytes())==stage['collection_sha256'],'Collection differs from the build.')
    subprocess.check_output(['/usr/bin/udisksctl','mount','-b',str(link)],text=True)
    got,root=survey.identify()
    require(got==link and root is not None,'Mount unavailable.')
    dest=root/'EFI/BOOT/BOOTX64.EFI'
    current=survey.digest(dest.read_bytes())
    require(current in (survey.ISOLATE,survey.MICRON),'Unexpected current EFI. Nothing changed on BLADEEFI.')
    folder=root/'EFI/BLADE27'
    require(not folder.is_symlink(),'Unexpected link.')
    folder.mkdir(exist_ok=True)
    target=folder/'FLAT.BIN'
    data=flat.read_bytes()
    if not target.is_file() or target.read_bytes()!=data:
        with tempfile.NamedTemporaryFile(dir=folder,delete=False,prefix='flat-',suffix='.tmp') as f:
            f.write(data);f.flush();os.fsync(f.fileno())
        tmp=Path(f.name)
        try:
            require(tmp.read_bytes()==data,'Collection copy verification failed.')
            os.replace(tmp,target)
        finally:
            tmp.unlink(missing_ok=True)
    require(target.read_bytes()==data,'Collection readback failed.')
    result=survey.deploy(root,PROJECT/'private/efi-backups',blob,lambda:None,survey.MICRON,current)
    subprocess.check_output(['/usr/bin/udisksctl','unmount','-b',str(link)],text=True)
    return result

def log(text):
    with LOG.open('a') as f:
        f.write(f'{datetime.now().isoformat(timespec="seconds")} {text}\n')

def main():
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gtk
    check='--check' in sys.argv[1:]
    def dialog(message,ask=False,button='Continue'):
        d=Gtk.MessageDialog(text='Blade Native 27 — macOS system partition',
            message_type=Gtk.MessageType.QUESTION if ask else Gtk.MessageType.INFO,
            buttons=Gtk.ButtonsType.NONE if ask else Gtk.ButtonsType.OK)
        d.format_secondary_text(message)
        if ask:
            d.add_button('Cancel',Gtk.ResponseType.CANCEL)
            d.add_button(button,Gtk.ResponseType.OK)
            d.set_default_response(Gtk.ResponseType.CANCEL)
        r=d.run();d.destroy()
        while Gtk.events_pending():Gtk.main_iteration()
        return r==Gtk.ResponseType.OK
    try:
        os.umask(0o077)
        require(os.geteuid()!=0,'Run this launcher as your normal desktop user.')
        device,p1,p2=state()
        expected,stage=expected_hash()
        layout=('512 GB Micron USB • serial ending 006D • '+str(device)+
                '\nKeep: 1 BLADEEFI 1 GiB (sectors 2048–2099199)'
                '\nAdd: 2 APFS macOS 27.2.1 system, 99.8 GiB (sectors 2099200–211400703)'
                '\nThe rest (about 376 GiB) stays free. The internal Arch drive is not touched.')
        window=Gtk.Window(title='Blade Native 27 — macOS system partition')
        window.set_default_size(460,-1)
        label=Gtk.Label(label='Starting…')
        label.set_margin_start(24);label.set_margin_end(24);label.set_margin_top(18);label.set_margin_bottom(18)
        window.add(label)
        def progress(text):
            def update(n):
                label.set_text(f'{text} {n>>30} of {ROOT_BYTES>>30} GiB.\nKeep the drive connected and this session open.')
                while Gtk.events_pending():Gtk.main_iteration()
            return update
        def busy(text):
            label.set_text(text);window.show_all()
            while Gtk.events_pending():Gtk.main_iteration()
        log(f'start check={check} partition2={bool(p2)}')
        if not dialog(layout+'\n\nFirst check the source image (about 1–2 minutes, nothing is written).',True,'Check source'):return
        busy('Checking the source image. Nothing is written.')
        source=source_hash(progress('Checking the source image, nothing is written:'))
        window.hide()
        log(f'source {source}')
        require(source==expected,'The system image changed since the rehearsal. Nothing written.')
        if check:
            return dialog('Check passed. Source image matches the rehearsal.\nPartition 2 '+
                          ('already exists as planned.' if p2 else 'would be created.')+'\nNothing was written.')
        step=('Partition 2 already exists. First read it back from the drive (about 10 minutes); '
              'copy again only if it differs, then add the two BLADEEFI files.' if p2 else
              'Add partition 2 and copy 99.8 GiB to it, then read it back from the drive and compare. '
              'This takes roughly 20–40 minutes.')
        if not dialog(layout+'\n\n'+step+' Undo: delete partition 2. Keep the drive connected.',True,
                      'Verify and finish' if p2 else 'Add and copy'):return
        conn=bus()
        link=next(p for p in Path('/dev/disk/by-id').glob('usb-*-part1')
                  if p.resolve()==Path('/dev',p1['name']))
        if any(p1['mountpoints'] or []):
            subprocess.check_output(['/usr/bin/udisksctl','unmount','-b',str(link)],text=True)
        existed=p2 is not None
        if p2 is None:
            create_partition(conn,device)
            time.sleep(1)
            device2,_,p2=state()
            require(device2==device and p2 is not None,'Partition 2 was not created as planned. Undo: delete it in Disks.')
        node=Path('/dev',p2['name'])
        busy('Opening partition 2…')
        log(f'partition {node}')
        # One handle for copy and readback: a second UDisks open timed out after a full copy.
        fd=open_partition(conn,node,'rw',os.O_EXCL|os.O_CLOEXEC)
        try:
            readback=None
            if existed:
                # An earlier run may already have copied it: verify first, copy only if needed.
                os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
                readback=read_root(fd,progress('Checking the existing partition on the drive:'))
                log(f'existing {readback}')
            if readback!=expected:
                os.lseek(fd,0,os.SEEK_SET)
                written=write_root(fd,progress('Copied'))
                log(f'written {written}')
                require(written==expected,'Source changed while copying.')
                # write_root synced and dropped the cache: these reads come from the drive.
                os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
                readback=read_root(fd,progress('Verified from the drive'))
        finally:
            os.close(fd)
        log(f'readback {readback}')
        require(readback==expected,'Readback differs from the source. Do not boot it; delete partition 2.')
        window.destroy()
        result=esp_files(link,stage,dialog)
        folder=Path(tempfile.mkdtemp(prefix='MICRON-',dir=PROJECT/'private/efi-backups'))
        (folder/'verified.json').write_text(json.dumps(dict(
            utc=datetime.now(timezone.utc).isoformat(),root_sha256=readback,
            root=dict(start=ROOT_START,sectors=ROOT_SECTORS,uuid=ROOT_UUID),
            esp=dict(start=ESP_START,sectors=ESP_SECTORS,uuid=ESP_UUID),
            efi_sha256=stage['returning_sha256'],collection_sha256=stage['collection_sha256']),indent=2))
        dialog('macOS system partition copied and verified from the drive.\n'+result+
               '\n\nAt your next planned F12 boot, select the Micron and photograph the whole screen. '
               'This EFI checks the system partition and collection, then returns. No kernel starts.')
        log('done '+result.replace('\n',' '))
    except Exception as e:
        import traceback
        log('stopped '+traceback.format_exc().replace('\n',' | '))
        dialog('Stopped. '+str(e)+'\nDetails: private/micron-install.log')

if __name__=='__main__':main()

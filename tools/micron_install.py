"""Put the 26B131 macOS system on the Micron's partition 2, then the desktop test kernel on BLADEEFI.

Runs as the desktop user through UDisks. Partition 1 (BLADEEFI) and the partition table are kept. Only blocks of
partition 2 that differ from the private image are written; then all of it is read back from the drive and compared.
Running it again after macOS has started puts the partition back to the image. --check changes nothing.
"""
import hashlib,json,mmap,os,subprocess,sys,tempfile
from datetime import datetime,timezone
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent))
import install_survey as survey
from micron_stage import (ESP_START,ESP_SECTORS,ESP_UUID,ROOT_START,ROOT_SECTORS,ROOT_UUID,
                          APFS_TYPE,IMAGE_ROOT_START,DISK_SECTORS,SYSTEM)

PROJECT=Path(__file__).resolve().parents[1]
SYSTEM=PROJECT/SYSTEM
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
    record=json.loads((SYSTEM.parent/'system.json').read_text())
    require(record['build']=='26B131' and record['size']==ROOT_BYTES,'Unexpected system image.')
    return record['system_sha256']

def bus():
    from gi.repository import Gio
    return Gio.bus_get_sync(Gio.BusType.SYSTEM,None)

SERVICE='org.freedesktop.UDisks2'

def call(conn,path,iface,method,args,reply,timeout=600000):
    from gi.repository import Gio,GLib
    return conn.call_sync(SERVICE,path,SERVICE+'.'+iface,method,args,
                          GLib.VariantType.new(reply) if reply else None,Gio.DBusCallFlags.NONE,timeout,None)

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

def update_root(fd,progress):
    """Write only the chunks that differ. Returns the source hash and the bytes written."""
    h=hashlib.sha256()
    done=changed=0
    os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
    with SYSTEM.open('rb') as f:
        f.seek(IMAGE_ROOT_START*512)
        while done<ROOT_BYTES:
            data=f.read(min(CHUNK,ROOT_BYTES-done))
            require(data,'Short system image.')
            h.update(data)
            old=bytearray()
            while len(old)<len(data):
                part=os.pread(fd,len(data)-len(old),done+len(old))
                require(part,'Read failed.')
                old+=part
            if old!=data:
                view,at=memoryview(data),done
                while view:
                    n=os.pwrite(fd,view,at)
                    require(n>0,'Write failed.')
                    view,at=view[n:],at+n
                changed+=len(data)
            done+=len(data)
            if done%STEP<CHUNK:
                os.posix_fadvise(f.fileno(),0,0,os.POSIX_FADV_DONTNEED)
                os.posix_fadvise(fd,0,done-STEP if done>STEP else 0,os.POSIX_FADV_DONTNEED)
                progress(done)
    os.fsync(fd)
    os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
    return h.hexdigest(),changed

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

def log(text):
    with LOG.open('a') as f:
        f.write(f'{datetime.now().isoformat(timespec="seconds")} {text}\n')

def main():
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gtk
    check='--check' in sys.argv[1:]
    def dialog(message,ask=False,button='Continue'):
        d=Gtk.MessageDialog(text='Blade Native 27 — macOS desktop test',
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
        require(p2 is not None,'The macOS partition is missing from the Micron. Nothing written.')
        expected=expected_hash()
        layout=('512 GB Micron USB • serial ending 006D • '+str(device)+
                '\nPartition 2, macOS 27.2.1, 99.8 GiB: its contents are replaced by the newer system image.'
                '\nPartition 1, BLADEEFI: the loader and the kernel are replaced after a backup.'
                '\nThe partition table and the internal Arch drive are not touched.')
        window=Gtk.Window(title='Blade Native 27 — macOS desktop test')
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
        log(f'start check={check}')
        if not dialog(layout+'\n\nFirst check the source image (nothing is written).',True,'Check source'):return
        busy('Checking the source image. Nothing is written.')
        source=source_hash(progress('Checking the source image, nothing is written:'))
        window.hide()
        log(f'source {source}')
        require(source==expected,'The system image has changed. Nothing written.')
        if check:
            return dialog('Check passed. The source image is intact and the Micron has the expected layout.\nNothing was written.')
        if not dialog(layout+'\n\nOnly blocks that differ are written. Then the whole partition is read back from the '
                      'drive and compared. Anything macOS saved on the Micron in an earlier test is erased.\n\n'
                      'Keep the drive connected.',True,'Replace macOS on the Micron'):return
        require(state()==(device,p1,p2),'The Micron changed. Nothing written.')
        conn=bus()
        node=Path('/dev',p2['name'])
        busy('Opening partition 2…')
        log(f'partition {node}')
        # One handle for copy and readback: a second UDisks open timed out after a full copy.
        fd=open_partition(conn,node,'rw',os.O_EXCL|os.O_CLOEXEC)
        try:
            written,changed=update_root(fd,progress('Comparing and updating:'))
            log(f'written {written} changed {changed}')
            require(written==expected,'Source changed while copying. Run this again before any boot.')
            # update_root synced and dropped the cache: these reads come from the drive.
            readback=read_root(fd,progress('Verified from the drive:'))
        finally:
            os.close(fd)
        log(f'readback {readback}')
        require(readback==expected,'Readback differs from the source. Do not boot it; run this again.')
        window.destroy()
        folder=Path(tempfile.mkdtemp(prefix='MICRON-',dir=PROJECT/'private/efi-backups'))
        (folder/'verified.json').write_text(json.dumps(dict(
            utc=datetime.now(timezone.utc).isoformat(),root_sha256=readback,changed_bytes=changed,
            root=dict(start=ROOT_START,sectors=ROOT_SECTORS,uuid=ROOT_UUID)),indent=2))
        link,root=survey.identify(require_system=True)
        if survey.desktop_installed(root):
            return dialog('macOS on the Micron is back to the clean image and verified.\nThe desktop test kernel is already installed.')
        survey.install_micron_entry(link,root,dialog)
        log('done')
    except Exception as e:
        import traceback
        log('stopped '+traceback.format_exc().replace('\n',' | '))
        dialog('Stopped. '+str(e)+'\nDetails: private/micron-install.log')

if __name__=='__main__':main()

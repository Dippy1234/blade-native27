"""macOS 27 onto the Surface's internal drive, from Apple's macOS 26 Recovery on the BLADE stick; everything is on the stick.

  python3 tools/surface_install.py prepare   pack the 26B131 system container (the same one the Micron runs) once
  python3 tools/surface_install.py stick     put the pack, its manifest and install27.sh on the stick's BLADE-DATA partition

prepare writes build/surface-install/system.tar.gz: one tar member, system.img, which is the container from the private
disk image padded with zeros to a whole number of 4 MiB blocks (so the Surface can read it back with dd bs=4m), plus
manifest.json. Nothing here writes to any disk but this laptop's build folder.

stick mounts BLADE-DATA (FAT32, so the pack goes in pieces under 4 GiB) through UDisks, writes blade27/ there, unmounts,
mounts again and reads every piece back against the pack. Only the BLADE stick (tools/surface_write.find_stick) is used.

For other people the pack must come from their own download of Apple's file (the stick maker's job, not done yet): today
it is made from this project's private image.

The Surface side, install27.sh, runs in Recovery's Terminal from the stick. It finds the one internal PCI-Express
solid-state disk, shows it, and erases it only after the owner types ERASE: a GPT with Apple's EFI partition, a 100 GiB
raw APFS partition for the container and free space after it (the container is grown into that space later). It then
unpacks the pieces from the stick with dd, reads the container back, compares its SHA-256 with the manifest, and writes
the partition's place to blade27/result.txt on the stick.
"""
import hashlib,json,os,subprocess,sys,tarfile,time
from pathlib import Path

PROJECT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(PROJECT/'tools'))
from micron_stage import SYSTEM,IMAGE_ROOT_START,ROOT_SECTORS

OUT=PROJECT/'build/surface-install'
PACK=OUT/'system.tar.gz'
MANIFEST=OUT/'manifest.json'
BLOCK=4<<20
CONTAINER=ROOT_SECTORS*512                               # 107162370048 bytes
PADDED=-(-CONTAINER//BLOCK)*BLOCK                         # a whole number of 4 MiB blocks
PARTITION=100<<30                                         # 100 GiB, more than PADDED
MEMBER='system.img'
PIECE=3900<<20                                            # FAT32 holds files under 4 GiB

def require(ok,reason):
    if not ok:raise SystemExit('surface_install: '+reason)

def pax_header(size):
    """A pax 'x' header carrying the size (ustar's field stops at 8 GiB) and the member's ustar header."""
    info=tarfile.TarInfo(MEMBER);info.size=size;info.mode=0o600;info.mtime=int(time.time())
    return info.tobuf(format=tarfile.PAX_FORMAT)

def prepare():
    require(SYSTEM.is_file(),f'{SYSTEM} is missing')
    require(PADDED<PARTITION,'container does not fit the partition')
    OUT.mkdir(parents=True,exist_ok=True)
    digest=hashlib.sha256()
    part=PACK.with_suffix('.part')
    with part.open('wb') as packed:
        gz=subprocess.Popen(['gzip','-1','-c'],stdin=subprocess.PIPE,stdout=packed)
        gz.stdin.write(pax_header(PADDED))
        start=IMAGE_ROOT_START*512
        fd=os.open(SYSTEM,os.O_RDONLY)
        try:
            done=0
            zero=bytes(BLOCK)
            while done<PADDED:
                n=min(BLOCK,PADDED-done)
                if done>=CONTAINER:data=zero[:n]
                else:
                    want=min(n,CONTAINER-done)
                    data=os.pread(fd,want,start+done)
                    require(len(data)==want,'short read from the system image')
                    if want<n:data+=zero[:n-want]
                digest.update(data);gz.stdin.write(data);done+=n
                if done%(8<<30)<BLOCK:print(f'  packed {done>>30} of {PADDED>>30} GiB',flush=True)
        finally:os.close(fd)
        gz.stdin.write(bytes(-PADDED%512))               # end of the member's last 512-byte record
        gz.stdin.write(bytes(1024))                      # end of archive
        gz.stdin.close()
        require(gz.wait()==0,'gzip failed')
    os.replace(part,PACK)
    manifest=dict(member=MEMBER,container_bytes=CONTAINER,padded_bytes=PADDED,blocks_4m=PADDED//BLOCK,
                  partition_bytes=PARTITION,sha256=digest.hexdigest(),pack_bytes=PACK.stat().st_size,
                  source=str(SYSTEM),source_offset=IMAGE_ROOT_START*512)
    MANIFEST.write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps(manifest,indent=2))

def script(manifest):
    text=(PROJECT/'tools/surface_install27.sh').read_text()
    start=json.loads((PROJECT/'build/surface-stage/startup/startup.json').read_text())
    for key,value in dict(SHA256=manifest['sha256'],BLOCKS=manifest['blocks_4m'],PACK_BYTES=manifest['pack_bytes'],
                          PARTITION_BYTES=manifest['partition_bytes'],MEMBER=manifest['member'],
                          PICKER_SHA=start['picker_sha256'],LOADER_SHA=start['loader_sha256'],FLAT_SHA=start['flat_sha256'],START_UUID=start['partition_uuid']).items():
        token='@'+key+'@'
        require(token in text,f'{token} missing from the installer')
        text=text.replace(token,str(value))
    import re
    require(not re.search(r'(?<!@)@[A-Z0-9_]+@(?!@)',text),'unfilled field in the installer')
    return text

APP_NAME='Install macOS 27'
APP=PROJECT/'build/surface-installer'/(APP_NAME+'.app')
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'

def build_app():
    """The window behind Recovery's "Install macOS 27" button (tools/surface_installer/main.m), x86_64 macOS 26, ad-hoc signed."""
    import plistlib,shutil
    if APP.exists():shutil.rmtree(APP)
    (APP/'Contents/MacOS').mkdir(parents=True)
    subprocess.run([str(CLANG),'-x','objective-c','-fobjc-arc','-O2','-Wall','-Wextra','-Wno-unused-parameter','-Werror',
                    '-framework','AppKit',str(PROJECT/'tools/surface_installer/main.m'),'-o',str(APP/'Contents/MacOS'/APP_NAME)],check=True)
    (APP/'Contents/Info.plist').write_bytes(plistlib.dumps(dict(
        CFBundleExecutable=APP_NAME,CFBundleIdentifier='org.bladenative27.install',CFBundleName=APP_NAME,
        CFBundleDisplayName=APP_NAME,CFBundlePackageType='APPL',CFBundleShortVersionString='1.0',CFBundleVersion='1',
        LSMinimumSystemVersion='26.0',NSPrincipalClass='NSApplication',NSHighResolutionCapable=True)))
    return APP

def put_app(folder):
    import shutil
    target=folder/(APP_NAME+'.app')
    if target.exists():shutil.rmtree(target)
    shutil.copytree(build_app(),target)
    return target

def udisks(*args):
    return subprocess.run(['udisksctl',*args],check=True,capture_output=True,text=True).stdout

def mount(device):
    out=udisks('mount','-b',device)
    require(' at ' in out,f'could not mount {device}: {out}')
    return Path(out.strip().rsplit(' at ',1)[1].rstrip('.'))

def stick():
    import surface_write
    require(PACK.is_file() and MANIFEST.is_file(),'run prepare first')
    manifest=json.loads(MANIFEST.read_text())
    require(manifest['pack_bytes']==PACK.stat().st_size,'pack changed since prepare')
    device='/dev/'+surface_write.find_stick()+'3'
    info=subprocess.check_output(['lsblk','-n','-o','LABEL,FSTYPE',device],text=True).split()
    require(info==['BLADE-DATA','vfat'],f'{device} is not BLADE-DATA: {info}')
    mounted=subprocess.check_output(['lsblk','-n','-o','MOUNTPOINTS',device],text=True).strip()
    root=Path(mounted) if mounted else mount(device)
    folder=root/'blade27'
    stat=os.statvfs(root);free=stat.f_bavail*stat.f_frsize
    old=sum(f.stat().st_size for f in folder.glob('*')) if folder.is_dir() else 0
    require(free+old>manifest['pack_bytes']+(64<<20),f'BLADE-DATA has {free>>20} MiB free, the pack needs {manifest["pack_bytes"]>>20}')
    folder.mkdir(exist_ok=True)
    for f in folder.glob('system.tar.gz.*'):f.unlink()
    source=hashlib.sha256();names=[];start=time.time();done=0
    with PACK.open('rb') as src:
        while True:
            name=f'system.tar.gz.{len(names):03d}'
            left=PIECE;wrote=0
            with (folder/name).open('wb') as out:
                while left and (chunk:=src.read(min(8<<20,left))):
                    source.update(chunk);out.write(chunk);left-=len(chunk);wrote+=len(chunk)
                out.flush();os.fsync(out.fileno())
            if not wrote:
                (folder/name).unlink();break
            names.append(name);done+=wrote
            print(f'  {name}: {done>>20} of {manifest["pack_bytes"]>>20} MiB, {done/(time.time()-start)/(1<<20):.1f} MiB/s',flush=True)
    manifest=dict(manifest,pieces=names,pack_sha256=source.hexdigest())
    (folder/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (folder/'install27.sh').write_text(script(manifest))
    put_app(folder)
    put_startup(folder)
    (folder/'result.txt').unlink(missing_ok=True)
    os.sync()
    udisks('unmount','-b',device)
    folder=mount(device)/'blade27'                        # read back after a fresh mount, not from the page cache
    back=hashlib.sha256()
    for n in names:
        with (folder/n).open('rb') as f:
            while chunk:=f.read(8<<20):back.update(chunk)
    require(back.hexdigest()==source.hexdigest(),'read-back of the pieces does not match the pack')
    require((folder/'install27.sh').read_text()==script(manifest),'installer read-back differs')
    for name in STARTUP_FILES:
        require((folder/'startup'/name).read_bytes()==(STARTUP/name).read_bytes(),f'startup/{name} read-back differs')
    require((folder/(APP_NAME+'.app')/'Contents/MacOS'/APP_NAME).read_bytes()==(APP/'Contents/MacOS'/APP_NAME).read_bytes(),'app read-back differs')
    udisks('unmount','-b',device)
    print(json.dumps(dict(device=device,pieces=len(names),pack_sha256=source.hexdigest(),verified=True)))

STARTUP=PROJECT/'build/surface-stage/startup'
STARTUP_FILES=('EFI/BOOT/BOOTX64.EFI','EFI/BLADE27/MAC.EFI','EFI/BLADE27/FLAT.BIN')

def put_startup(folder):
    """The three start-up files for "Start Without USB" (install27.sh --startup), from surface_write.py."""
    import shutil
    start=json.loads((STARTUP/'startup.json').read_text())
    for name,key in zip(STARTUP_FILES,('picker_sha256','loader_sha256','flat_sha256')):
        require(hashlib.sha256((STARTUP/name).read_bytes()).hexdigest()==start[key],f'{name} differs from startup.json')
    target=folder/'startup'
    if target.exists():shutil.rmtree(target)
    for name in STARTUP_FILES:
        (target/name).parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(STARTUP/name,target/name)

def extras():
    """The app and installer only, beside pieces already on the stick (their manifest there must match this pack)."""
    import surface_write
    device='/dev/'+surface_write.find_stick()+'3'
    mounted=subprocess.check_output(['lsblk','-n','-o','MOUNTPOINTS',device],text=True).strip()
    folder=(Path(mounted) if mounted else mount(device))/'blade27'
    manifest=json.loads((folder/'manifest.json').read_text())
    require(manifest['sha256']==json.loads(MANIFEST.read_text())['sha256'],'the pieces on the stick are from another pack')
    local=hashlib.sha256()
    with PACK.open('rb') as f:
        while chunk:=f.read(8<<20):local.update(chunk)
    require(manifest.get('pack_sha256')==local.hexdigest(),'the pieces on the stick were not all written from this pack')
    (folder/'install27.sh').write_text(script(manifest))
    put_app(folder)
    put_startup(folder)
    os.sync();udisks('unmount','-b',device)
    folder=mount(device)/'blade27'
    back=hashlib.sha256()
    for n in manifest['pieces']:
        with (folder/n).open('rb') as f:
            while chunk:=f.read(8<<20):back.update(chunk)
    require(back.hexdigest()==local.hexdigest(),'read-back of the pieces does not match the pack')
    require((folder/'install27.sh').read_text()==script(manifest),'installer read-back differs')
    for name in STARTUP_FILES:
        require((folder/'startup'/name).read_bytes()==(STARTUP/name).read_bytes(),f'startup/{name} read-back differs')
    require((folder/(APP_NAME+'.app')/'Contents/MacOS'/APP_NAME).read_bytes()==(APP/'Contents/MacOS'/APP_NAME).read_bytes(),'app read-back differs')
    udisks('unmount','-b',device)
    print('pieces, app and installer on the stick, all read back and matching')

if __name__=='__main__':
    require(len(sys.argv)==2 and sys.argv[1] in ('prepare','stick','app','extras'),'usage: surface_install.py prepare|stick|app|extras')
    {'prepare':prepare,'stick':stick,'app':build_app,'extras':extras}[sys.argv[1]]()

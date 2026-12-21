"""Fresh, disposable regular files only. No mounts, loop devices or installer."""
from pathlib import Path
import os,struct,subprocess,tempfile,json,hashlib
from pe import verify
from inspect_macho import require
def run(*args,**kw):
    return subprocess.run(args,check=True,**kw)
def make(usb=False,collection=False):
    payload=None
    if collection:
        from collection_probe import OUT,checked_layout
        run('bash','efi/preflight.sh','--collection')
        payload=OUT/'zero-slide.bin'
        require(checked_layout()['sha256']==hashlib.sha256(payload.read_bytes()).hexdigest())
    os.umask(0o077)
    out=Path(tempfile.mkdtemp(dir='build',prefix='collection-' if collection else 'usb-' if usb else 'diagnostic-'))
    img=out/'disk.img'
    esp=out/'esp.img'
    binary=Path('build/preflight-collection' if collection else 'build/preflight' if usb else 'build')/'EFI/BOOT/BOOTX64.EFI'
    loader=binary.read_bytes()
    verify(loader)
    with img.open('xb') as f:f.truncate(128<<20 if collection else 64160400896 if usb else 512<<20)
    with esp.open('xb') as f:f.truncate(64<<20)
    layout="""label: gpt
start=2048,size=131072,type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B,name=Diagnostic
start=133120,type=7C3457EF-0000-11AA-AA11-00306543ECAC,name=Empty-reservation
"""
    if usb or collection:layout=layout.split('start=133120')[0]
    run('sfdisk','--no-reread' ,'--no-tell-kernel',img,input=layout,text=True)
    run('sfdisk','--verify',img)
    parts=json.loads(subprocess.check_output(['sfdisk','--json',img]))['partitiontable']['partitions']
    require([(p['start'],p['type'].upper()) for p in parts]==[(2048,'C12A7328-F81F-11D2-BA4B-00A0C93EC93B'),(133120,'7C3457EF-0000-11AA-AA11-00306543ECAC')][:1 if usb or collection else 2])
    data=make_esp(esp,loader,payload)
    with img.open('r+b') as f:
        f.seek(2048*512)
        f.write(data)
        f.seek(2048*512)
        require(f.read(len(data))==data)
        f.seek(133120*512)
        require(f.read(4096)==bytes(4096))
    run('sfdisk','--verify',img)
    from readback import check
    check(img,binary,payload)
    print(img,hashlib.sha256(loader).hexdigest(),'NO APFS / NO ROOT')
    return img
def make_esp(esp,loader,payload,probes=None):
    run('mkfs.fat','-F','32','-s','1','-h','2048','-n','BLADE27',esp)
    data=bytearray(esp.read_bytes())
    reserved=struct.unpack_from('<H',data,14)[0]
    fat=struct.unpack_from('<I',data,36)[0]
    require(data[13]==1 and data[16]==2 and data[44:48]==b'\2\0\0\0')
    def offset(c):return (reserved+2*fat+c-2)*512
    def entry(c,i,name,target,size=0):
        require(len(name)==11)
        require(0<=i<16 and 2<=c and 0<=target<0xffffff0)
        struct.pack_into('<11sB8xH4xHI',data,offset(c)+32*i,name,32 if size else 16,target>>16,target&65535,size)
    count=(len(loader)+511)//512
    require(count<64000 and offset(5+count)<=len(data))
    for c in range(3,5+count):
        for copy in range(2):
            struct.pack_into('<I',data,(reserved+copy*fat)*512+4*c,c+1 if 5<=c<4+count else 0xfffffff)
    entry(2,1,b'EFI        ',3)
    for c in [3,4]:
        entry(c,0,b'.          ',c)
        entry(c,1,b'..         ',0 if c==3 else 3)
    entry(3,2,b'BOOT       ',4)
    entry(4,2,b'BOOTX64 EFI',5,len(loader))
    data[offset(5):offset(5)+len(loader)]=loader
    free=5+count
    if payload:
        folder=free
        blob=payload.read_bytes()
        free=folder+1+(len(blob)+511)//512
        require(folder+1<65536 and offset(free)<=len(data))
        entry(3,3,b'BLADE27    ',folder)
        entry(folder,0,b'.          ',folder)
        entry(folder,1,b'..         ',3)
        entry(folder,2,b'FLAT    BIN',folder+1,len(blob))
        for c in range(folder,free):
            for copy in range(2):
                struct.pack_into('<I',data,(reserved+copy*fat)*512+4*c,
                                 0xfffffff if c in (folder,free-1) else c+1)
        data[offset(folder+1):offset(folder+1)+len(blob)]=blob
    if probes:
        require(not payload and len(probes)<=14)
        folder=free
        free+=1
        entry(3,3,b'PROBES     ',folder)
        entry(folder,0,b'.          ',folder)
        entry(folder,1,b'..         ',3)
        for copy in range(2):
            struct.pack_into('<I',data,(reserved+copy*fat)*512+4*folder,0xfffffff)
        for i,(name,path) in enumerate(probes.items(),2):
            blob=path.read_bytes()
            verify(blob)
            first=free
            free+=(len(blob)+511)//512
            require(offset(free)<=len(data) and 4*free<=512*fat)
            entry(folder,i,name,first,len(blob))
            data[offset(first):offset(first)+len(blob)]=blob
            for c in range(first,free):
                for copy in range(2):
                    struct.pack_into('<I',data,(reserved+copy*fat)*512+4*c,
                                     c+1 if c+1<free else 0xfffffff)
    # One sector per cluster. Count clusters the FAT can describe, not bytes left.
    total=struct.unpack_from('<H',data,19)[0] or struct.unpack_from('<I',data,32)[0]
    clusters=min(total-reserved-2*fat,fat*128-2)
    for sec in (1,7):
        struct.pack_into('<II',data,512*sec+488,clusters+2-free,free)
    esp.write_bytes(data)
    run('fsck.fat','-vn',esp)
    return data

if __name__=='__main__':
    import sys
    import argparse
    parser=argparse.ArgumentParser()
    options=parser.add_mutually_exclusive_group()
    options.add_argument('--usb',action='store_true')
    options.add_argument('--collection',action='store_true')
    args=parser.parse_args()
    make(args.usb,args.collection)

def make_esp_files(esp,files,label='BLADE27'):
    """A FAT32 boot partition holding the given files: [('EFI/BOOT/BOOTX64.EFI',bytes),...], 8.3 names only. One sector
    per cluster, as make_esp; each folder one cluster (up to 16 entries), each file in one run of clusters."""
    run('mkfs.fat','-F','32','-s','1','-h','2048','-n',label,esp)
    data=bytearray(esp.read_bytes())
    reserved=struct.unpack_from('<H',data,14)[0]
    fat=struct.unpack_from('<I',data,36)[0]
    require(data[13]==1 and data[16]==2 and data[44:48]==b'\2\0\0\0')
    def offset(c):return (reserved+2*fat+c-2)*512
    def link(c,value):
        require(4*c<512*fat)
        for copy in range(2):struct.pack_into('<I',data,(reserved+copy*fat)*512+4*c,value)
    def short(name):
        base,_,ext=name.upper().partition('.')
        require(1<=len(base)<=8 and len(ext)<=3 and all(ch.isalnum() or ch in '-_' for ch in base+ext))
        return (base.ljust(8)+ext.ljust(3)).encode()
    folders={'':2};used={2:1}           # root: entry 0 is the volume label mkfs.fat wrote
    free=3
    def entry(folder,name,target,size,is_dir):
        i=used[folder];require(i<16);used[folder]=i+1
        struct.pack_into('<11sB8xH4xHI',data,offset(folder)+32*i,name,16 if is_dir else 32,target>>16,target&65535,size)
    def folder_of(path):
        nonlocal free
        if path in folders:return folders[path]
        parent,_,name=path.rpartition('/')
        up=folder_of(parent)
        c=free;free+=1;link(c,0xfffffff);require(offset(free)<=len(data))
        data[offset(c):offset(c)+512]=bytes(512)
        used[c]=0
        entry(c,b'.          ',c,0,True);entry(c,b'..         ',0 if up==2 else up,0,True)
        entry(up,short(name),c,0,True)
        folders[path]=c
        return c
    for path,blob in files:
        parent,_,name=path.rpartition('/')
        where=folder_of(parent)
        count=max(1,(len(blob)+511)//512)
        first=free;free+=count
        require(free<0xffffff0 and offset(free)<=len(data))
        for c in range(first,free):link(c,c+1 if c+1<free else 0xfffffff)
        data[offset(first):offset(first)+len(blob)]=blob
        entry(where,short(name),first,len(blob),False)
    total=struct.unpack_from('<H',data,19)[0] or struct.unpack_from('<I',data,32)[0]
    clusters=min(total-reserved-2*fat,fat*128-2)
    for sec in (1,7):
        struct.pack_into('<II',data,512*sec+488,clusters+2-free,free)
    esp.write_bytes(data)

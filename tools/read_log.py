#!/usr/bin/python3 -I
"""Copy macOS's boot log from the Micron to private/boot-logs. Opens the macOS partition for reading only.

Our laptop kernel writes the log (rootprobe/darwin27/boot_log.inc). The owner's names are replaced before anything is
saved or shown.
"""
import os,plistlib,re,sys,tempfile
from datetime import datetime
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import micron_install as micron
from apfs_files import Volume
from apfs_system import system

LOG='private/var/db/blade-boot.log'
TEXTURES='XnuCpuMetal-texture.log'         # the Metal plugin's, of WindowServer's surfaces
USERS='private/var/db/dslocal/nodes/Default/users'

def names(volume,path):
    skip=12 if volume.hashed else 10
    return [k[skip:-1].decode() for k,_ in volume.records(volume.lookup(path),9)]

def owners(volume):
    """The short and full names of the people with an account."""
    found=[]
    for name in names(volume,'Users'):
        if name in ('Shared','.localized'):continue
        found.append(name)
        try:found+=plistlib.loads(volume.read(f'{USERS}/{name}.plist',1<<20)).get('realname',[])
        except FileNotFoundError:pass
    return found

def hide(text,people):
    words={w for p in people for w in (p,*p.split()) if len(w)>1}
    for word in sorted(words,key=len,reverse=True):
        text=re.sub(r'(?<![A-Za-z0-9])'+re.escape(word)+r'(?![A-Za-z0-9])','OWNER',text,flags=re.I)
    text=re.sub(r'\b(IRK|DHK|LTK|CSRK|IR|ER)=.*',r'\1=HIDDEN',text)   # bluetoothd's own keys
    # The wireless programs' and drivers' lines: hardware addresses and network names.
    text=re.sub(r'(?i)\b(?:[0-9a-f]{1,2}[:-]){5}[0-9a-f]{1,2}\b','ADDRESS',text)
    return re.sub(r'(?im)(\b[bs]?ssid\b\W{1,3}).*',r'\1HIDDEN',text)

def extract(f,start,size):
    found=system(f,start,size,used=True)
    volume=Volume(f,start,size,found['members']['Data']['block'])
    people=owners(volume)
    try:text=volume.read(LOG,40<<20).decode(errors='replace')
    except FileNotFoundError:text=None
    if text:
        for folder in ('private/tmp','Library/Logs'):
            try:text+=f'\n==== {folder}/{TEXTURES} ====\n'+volume.read(f'{folder}/{TEXTURES}',4<<20).decode(errors='replace')[-200000:]
            except FileNotFoundError:pass
    return len([n for n in names(volume,'Users') if n not in ('Shared','.localized')]),text and hide(text,people)

def main():
    os.umask(0o077)
    micron.require(os.geteuid()!=0,'Run this as your normal desktop user.')
    device,_,part=micron.state()
    micron.require(part is not None,'The macOS partition is missing from the Micron.')
    fd=micron.open_partition(micron.bus(),Path('/dev',part['name']),'r',os.O_CLOEXEC)
    with os.fdopen(fd,'rb') as f:accounts,text=extract(f,0,micron.ROOT_BYTES)
    print('Accounts in macOS:',accounts)
    if not text:
        print('No boot log on the Micron yet.')
        return
    folder=micron.PROJECT/'private/boot-logs'
    folder.mkdir(mode=0o700,exist_ok=True)
    out=folder/(datetime.now().strftime('%Y%m%d-%H%M%S')+'.log')
    out.write_text(text)
    print('Saved, with your names hidden:',out)

if __name__=='__main__':
    try:main()
    except Exception as e:sys.exit('Stopped, nothing was changed. '+(str(e) or repr(e)))

#!/usr/bin/python3 -I
"""The owner chooses the name and password of their macOS account. Run from the desktop, as the normal user.

Writes one file, BLADE-ACCOUNT.BIN, to the Micron's BLADEEFI partition. It holds a salted PBKDF2 hash, as macOS itself
keeps it, never the password. Nothing is kept on this laptop or printed. At the next start our kernel makes the account
from it (rootprobe/darwin27/account.inc), unless an account of that name exists.
"""
import hashlib,os,plistlib,re,struct,sys,tempfile,uuid,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import install_survey as survey
import vm_account

NAME='BLADE-ACCOUNT.BIN'
BYTES=16384
ROUNDS=120000
ROOT='/System/Volumes/Data/'
RECORDS=ROOT+vm_account.DSLOCAL
FOLDERS=('Desktop','Documents','Downloads','Library','Library/Preferences','Movies','Music','Pictures','Public')

def problem(full,name,password,again):
    if not full.strip() or len(full)>60 or not full.isprintable():return 'Enter your name.'
    if not re.fullmatch('[a-z][a-z0-9]{0,19}',name):return 'The account name needs 1 to 20 small letters or digits, and a letter first.'
    if (vm_account.TEMPLATE/vm_account.DSLOCAL/'users'/(name+'.plist')).exists() or name in ('admin','staff','wheel','shared','guest'):
        return 'macOS uses that account name itself. Choose another.'
    if not re.fullmatch('[A-Za-z0-9]{4,64}',password):
        return 'The password needs 4 to 64 letters or digits. Leave out signs for now: macOS may start with another keyboard layout.'
    if password!=again:return 'The two passwords differ.'

def items(full,name,password):
    """(path, data or None for a folder, uid, gid, mode). The account's own record is last."""
    dump=lambda value:plistlib.dumps(value,fmt=plistlib.FMT_BINARY)
    guid=str(uuid.uuid4()).upper()
    salt=os.urandom(32)
    for group in ('admin','staff'):
        record=plistlib.loads((vm_account.TEMPLATE/vm_account.DSLOCAL/f'groups/{group}.plist').read_bytes())
        for key,value in (('users',name),('groupmembers',guid)):
            record[key]=[*record.get(key,[]),value]
        yield f'{RECORDS}/groups/{group}.plist',dump(record),0,0,0o600
    home=f'{ROOT}Users/{name}'
    yield home,None,501,20,0o755
    for folder in FOLDERS:
        yield f'{home}/{folder}',None,501,20,0o755 if folder=='Public' else 0o700
    # Setup Assistant needs Metal, so it is marked as seen, as in the VM.
    for path,data,uid,gid,mode,_ in vm_account.entries():
        if path.startswith(f'Users/{vm_account.NAME}/') and data is not None:
            yield home+path[len(f'Users/{vm_account.NAME}'):],data,uid,gid,mode
    shadow=dump({'SALTED-SHA512-PBKDF2':{'entropy':hashlib.pbkdf2_hmac('sha512',password.encode(),salt,ROUNDS,128),
                                         'iterations':ROUNDS,'salt':salt}})
    yield f'{RECORDS}/users/{name}.plist',dump({
        'name':[name],'uid':['501'],'gid':['20'],'home':['/Users/'+name],'shell':['/bin/zsh'],'realname':[full.strip()],
        'generateduid':[guid],'passwd':['********'],'ShadowHashData':[shadow],
        'authentication_authority':[';ShadowHash;HASHLIST:<SALTED-SHA512-PBKDF2>']}),0,0,0o600

def build(full,name,password):
    """The file that rootprobe/blade_account.h describes."""
    reason=problem(full,name,password,password)
    survey.require(not reason,reason)
    body,count=b'',0
    for path,data,uid,gid,mode in items(full,name,password):
        text=path.encode()+b'\0'
        body+=struct.pack('<HHIIII',len(text),mode,uid,gid,len(data or b''),int(data is None))+text+(data or b'')
        count+=1
    blob=b'BLADEAC1'+struct.pack('<III',len(body),zlib.crc32(body),count)+body
    survey.require(len(blob)<=BYTES,'The account does not fit.')
    return blob.ljust(BYTES,b'\0')

def save(root,blob,recheck):
    recheck()
    target=root/NAME
    survey.require(not target.is_symlink(),'Unexpected link on the Micron.')
    with tempfile.NamedTemporaryFile(dir=root,delete=False,prefix='account-',suffix='.tmp') as f:
        tmp=Path(f.name)
        f.write(blob);f.flush();os.fsync(f.fileno())
    try:
        survey.require(tmp.read_bytes()==blob,'The file was not written correctly.')
        recheck()
        os.replace(tmp,target)
    finally:tmp.unlink(missing_ok=True)
    folder=os.open(root,os.O_RDONLY)
    try:os.fsync(folder)
    finally:os.close(folder)
    survey.require(target.read_bytes()==blob,'The file was not written correctly.')

SURFACE='--surface' in sys.argv[1:]   # the BLADE stick's boot partition instead of the Micron's

def surface_identify(*,require_system=True):
    """Like install_survey.identify for the Surface stick: (partition link, mount point or None)."""
    import json,subprocess,surface_stage,surface_write
    disk=surface_write.find_stick()
    link=Path('/dev/disk/by-partuuid',surface_stage.ESP_UUID.lower())
    node=link.resolve(strict=True)
    survey.require(node.name.startswith(disk) and node==Path('/dev',disk+'1'),"The stick's boot partition is not where expected.")
    rows=json.loads(subprocess.check_output(['lsblk','-J','-o','MOUNTPOINTS,FSTYPE',str(node)]))['blockdevices'][0]
    survey.require(rows['fstype']=='vfat',"The stick's boot partition is not FAT.")
    mounts=[m for m in rows['mountpoints'] if m]
    return link,(Path(mounts[0]) if mounts else None)

def surface_fingerprint(link):
    node=link.resolve(strict=True)
    parent=Path('/sys/class/block',node.name).resolve(strict=True).parent
    return node,node.stat().st_rdev,(parent/'diskseq').read_text().strip()

if SURFACE:
    survey.identify,survey.fingerprint=surface_identify,surface_fingerprint

def main():
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gtk
    def message(text,parent=None):
        d=Gtk.MessageDialog(transient_for=parent,text='Blade Native 27 — macOS account',buttons=Gtk.ButtonsType.OK)
        d.format_secondary_text(text);d.run();d.destroy()
    try:
        os.umask(0o077)
        survey.require(os.geteuid()!=0,'Run this as your normal desktop user.')
        survey.identify(require_system=True)
        window=Gtk.Dialog(title='Blade Native 27 — macOS account')
        window.add_button('Cancel',Gtk.ResponseType.CANCEL)
        window.add_button('Save to the stick' if SURFACE else 'Save to the Micron',Gtk.ResponseType.OK)
        window.set_default_response(Gtk.ResponseType.OK)
        grid=Gtk.Grid(column_spacing=12,row_spacing=8,margin=18)
        note=Gtk.Label(label=('Choose the account for macOS 27 on the Surface. It will be an administrator.\n' if SURFACE else
                              'Choose the account for macOS on the Micron. It will be an administrator.\n')+
                       'Use letters and digits in the password, no signs for now. You can change it later in macOS.\n'
                       'The password is not stored anywhere, only a salted hash of it on the '+('stick.' if SURFACE else 'Micron.'),xalign=0)
        grid.attach(note,0,0,2,1)
        fields=[]
        for i,text in enumerate(('Your name','Account name','Password','Password again')):
            entry=Gtk.Entry(width_chars=32,activates_default=True,visibility=i<2)
            if i>1:entry.set_input_purpose(Gtk.InputPurpose.PASSWORD)
            grid.attach(Gtk.Label(label=text,xalign=1),0,i+1,1,1);grid.attach(entry,1,i+1,1,1)
            fields.append(entry)
        fields[0].connect('changed',lambda e:fields[1].set_text(re.sub('[^a-z0-9]','',(e.get_text().split() or [''])[0].lower())[:20]))
        window.get_content_area().add(grid)
        window.show_all()
        while True:
            if window.run()!=Gtk.ResponseType.OK:return
            values=[f.get_text() for f in fields]
            reason=problem(*values)
            if not reason:break
            message(reason,window)
        window.destroy()
        blob=build(*values[:3])
        del values
        link,root=survey.identify(require_system=True)
        original=survey.fingerprint(link)
        if root is None:
            survey.command('/usr/bin/udisksctl','mount','-b',str(link))
            _,root=survey.identify(require_system=True)
        survey.require(root is not None and not os.statvfs(root).f_flag&os.ST_RDONLY,'BLADEEFI cannot be written.')
        def recheck():
            survey.require(survey.identify(require_system=True)==(link,root) and survey.fingerprint(link)==original,
                           'The drive changed. Stopped.')
        save(root,blob,recheck)
        survey.command('/usr/bin/udisksctl','unmount','-b',str(link))
        message('Saved and checked. macOS makes the account at its next start.')
    except Exception as e:
        message('Stopped. '+str(e))

if __name__=='__main__':main()

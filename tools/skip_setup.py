"""Puts the owner's present login on another macOS's Data volume and marks its first setup as finished, so that it starts at the login screen.
Used by tools/skip_setup.sh as root. The account's record is macOS's own; its password hash is copied as it is, never shown. Not copied: SecureToken and
Kerberos entries, which belong to the old volume. Everything that is replaced goes to private/var/db/blade-before-account first (undo)."""
import os,plistlib,shutil,sys,uuid
from pathlib import Path

NODE='private/var/db/dslocal/nodes/Default'
KEPT='private/var/db/blade-before-account'
FOLDERS=('Desktop','Documents','Downloads','Library','Library/Preferences','Movies','Music','Pictures','Public')

def need(ok,why):
    if not ok:raise SystemExit('STOPPED: '+why)

def record(old,guid):
    name=old['name'][0]
    need(old['uid'][0]=='501' and name.isascii() and name.replace('_','').replace('-','').replace('.','').isalnum() and name[0].isalnum(),'this account is not one the script knows')
    need(old.get('ShadowHashData') and any('SALTED-SHA512-PBKDF2' in a for a in old.get('authentication_authority',[])),'the account has no password of the usual kind')
    shadow=[a for a in old['authentication_authority'] if a.startswith(';ShadowHash;')][:1]
    return dict(name=[name],uid=['501'],gid=['20'],home=['/Users/'+name],shell=['/bin/zsh'],realname=old['realname'][:1],generateduid=[guid],
                passwd=['********'],ShadowHashData=old['ShadowHashData'],authentication_authority=shadow)

def seen(old,version,build):
    """The owner's own marks that the after-login questions were seen, for the new version."""
    out={k:v for k,v in old.items() if isinstance(v,(int,str))}
    for k,v in out.items():
        if isinstance(v,str) and k!='selectedFDEEscrowType':out[k]=build if 'Build' in k else version
    out.update(MiniBuddyLaunchReason=0,MiniBuddyShouldLaunchToResumeSetup=0,LastSeenBuddyBuildVersion=build,LastSeenCloudProductVersion=version)
    return out

def write(path,data,mode,uid,gid,own):
    new=path.with_name(path.name+'.blade-new')
    handle=os.open(new,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600)
    with os.fdopen(handle,'wb') as f:f.write(data);f.flush();os.fsync(f.fileno())
    own(new,uid,gid);os.chmod(new,mode);os.replace(new,path)

def put(old,marks,data,version,build,settings=None,own=os.chown):
    """old: the account's record; marks: its com.apple.SetupAssistant settings; data: the new Data volume."""
    node,kept=data/NODE,data/KEPT
    need((node/'groups/admin.plist').is_file(),'the new system has no account folder yet')
    others=[p.name for p in (node/'users').glob('*.plist') if any(500<int(u)<60000 for u in plistlib.loads(p.read_bytes()).get('uid',[]) if u.lstrip('-').isdigit())]
    need(not others,'the new system already has an account')
    need(not kept.exists(),'an earlier run is still there. Use --undo first')
    guid=str(uuid.uuid4()).upper();rec=record(old,guid);name=rec['name'][0];home=data/'Users'/name
    need(not (node/f'users/{name}.plist').exists() and not home.exists(),'that account name is already used there')
    kept.mkdir(mode=0o700)
    binary=lambda v:plistlib.dumps(v,fmt=plistlib.FMT_BINARY)
    shutil.copy2(node/'groups/admin.plist',kept/'admin.plist')
    write(kept/'name',name.encode(),0o600,0,0,own)
    for p in node.glob('sqlindex*'):os.replace(p,kept/p.name)         # opendirectoryd makes its index anew
    home.mkdir(mode=0o755);own(home,501,20)
    for f in FOLDERS:
        (home/f).mkdir();os.chmod(home/f,0o755 if f=='Public' else 0o700);own(home/f,501,20)
    prefs=home/'Library/Preferences'
    write(prefs/'com.apple.SetupAssistant.plist',binary(seen(marks,version,build)),0o600,501,20,own)
    write(prefs/'com.apple.loginwindow.plist',binary({'MiniBuddyLaunch':False}),0o600,501,20,own)
    write(home/'.skipbuddy',b'',0o644,501,20,own)
    for file,value in (settings or {}).items():                         # language and keyboard, so the password can be typed
        target=data/'Library/Preferences'/file
        if not target.exists():write(target,binary(value),0o644,0,0,own)
    group=plistlib.loads((node/'groups/admin.plist').read_bytes())
    group['users']=[*group.get('users',[]),name];group['groupmembers']=[*group.get('groupmembers',[]),guid]
    write(node/'groups/admin.plist',binary(group),0o600,0,0,own)
    write(node/f'users/{name}.plist',binary(rec),0o600,0,0,own)
    write(data/'private/var/db/.AppleSetupDone',b'',0o644,0,0,own)

def undo(data):
    node,kept=data/NODE,data/KEPT
    need((kept/'name').is_file(),'there is nothing to undo')
    name=(kept/'name').read_text();need(name and '/' not in name and not name.startswith('.'),'the note about the account is damaged')
    (data/'private/var/db/.AppleSetupDone').unlink(missing_ok=True)
    (node/f'users/{name}.plist').unlink(missing_ok=True)
    os.replace(kept/'admin.plist',node/'groups/admin.plist')
    for p in node.glob('sqlindex*'):p.unlink()
    home=data/'Users'/name
    if home.is_dir() and not home.is_symlink():os.replace(home,data/'Users'/f'{name}.before-{uuid.uuid4().hex[:6]}')     # kept, never deleted
    shutil.rmtree(kept)

if __name__=='__main__':
    what,data=sys.argv[1],Path(sys.argv[2])
    need(os.geteuid()==0,'run it with sudo')
    if what=='undo':undo(data);raise SystemExit
    user,version,build=sys.argv[3:6]
    need(user.isascii() and '/' not in user and user!='root','start it from your own account')
    load=lambda p:plistlib.loads(p.read_bytes()) if p.is_file() else {}
    present=load(Path('/')/NODE/f'users/{user}.plist')
    need(present,'your account record was not found')
    glob=load(Path('/Library/Preferences/.GlobalPreferences.plist'))
    settings={'.GlobalPreferences.plist':{k:glob[k] for k in ('AppleLanguages','AppleLocale','Country') if k in glob},
              'com.apple.HIToolbox.plist':load(Path('/Library/Preferences/com.apple.HIToolbox.plist'))}
    put(present,load(Path(f'/Users/{user}/Library/Preferences/com.apple.SetupAssistant.plist')),data,version,build,{k:v for k,v in settings.items() if v})

#!/usr/bin/env python3
"""Blade Updater's engine. The window (updater/main.m) only shows what this prints.
  engine.py plan        one JSON object: versions and every step's state
  engine.py run STEP    does one step; prints "@@P percent text" lines; exit 0 only if it really worked
It never needs root and never writes to a disk, a partition or the running system. It asks Apple's public list of restore
files, the same one anybody can open, and sends nothing about this Mac."""
import hashlib,json,os,plistlib,re,shutil,subprocess,sys,time,urllib.request
from pathlib import Path

ROOT=Path(os.environ.get('BLADE_UPDATER_ROOT',Path(__file__).resolve().parent.parent))
BUILD=ROOT/'build'
STATE=BUILD/'updater'
LIST='https://mesu.apple.com/assets/macos/com_apple_macOSIPSW/com_apple_macOSIPSW.xml'
HOST='https://updates.cdn-apple.com/'
AGENT={'User-Agent':'BladeUpdater/0.1'}
KNOWN_KERNELS=('26B131','26C91')            # tools/rebuild.sh accepts these
ROOM=90*10**9                               # the file, its unpacked parts and the new system

class Stop(Exception):pass
def say(percent,text):print(f'@@P {percent:.1f} {text}',flush=True)
def running():
    v=plistlib.loads(Path('/System/Library/CoreServices/SystemVersion.plist').read_bytes())
    return v['ProductVersion'],v['ProductBuildVersion']
def number(version):return tuple(int(x) for x in version.split('.'))

def newest(data):
    """The newest Mac restore file in Apple's list: version, build, url, sha1."""
    found={}
    def walk(node):
        if isinstance(node,dict):
            if {'FirmwareURL','ProductVersion','BuildVersion','FirmwareSHA1'}<=node.keys():
                found[node['ProductVersion'],node['BuildVersion']]=(node['FirmwareURL'],node['FirmwareSHA1'].lower())
            for v in node.values():walk(v)
    walk(plistlib.loads(data))
    rows=[(number(v),v,b,u,s) for (v,b),(u,s) in found.items() if re.fullmatch(r'\d+(\.\d+){0,2}',v)
          and re.fullmatch(r'[0-9A-Za-z]+',b) and u.startswith(HOST) and u.endswith('.ipsw') and re.fullmatch(r'[0-9a-f]{40}',s)]
    if not rows:raise Stop("Apple's list had no Mac restore file in it")
    _,version,build,url,sha1=max(rows)
    return dict(version=version,build=build,url=url,sha1=sha1)

def latest(fresh=False):
    saved=STATE/'latest.json'
    if not fresh and saved.exists() and time.time()-saved.stat().st_mtime<6*3600:return json.loads(saved.read_text())
    with urllib.request.urlopen(urllib.request.Request(LIST,headers=AGENT),timeout=30) as r:found=newest(r.read())
    with urllib.request.urlopen(urllib.request.Request(found['url'],headers=AGENT,method='HEAD'),timeout=30) as r:
        found['size']=int(r.headers['Content-Length'])
    STATE.mkdir(parents=True,exist_ok=True);saved.write_text(json.dumps(found))
    return found

def folder(new):return BUILD/new['version']
def ipsw(new):return folder(new)/new['url'].rsplit('/',1)[1]
def stamp(path):s=path.stat();return [s.st_size,s.st_mtime_ns]
def checked(new):
    note=STATE/f"checked-{new['build']}.json"
    return ipsw(new).exists() and note.exists() and json.loads(note.read_text())==stamp(ipsw(new))
def converted(new):
    """What the Hao conversion left: (all pieces there, what is missing)."""
    base=folder(new);out=base/'out';embed=base/'work'/f"embed-{new['build']}"/'manifest.json'
    need=[out/p for p in ('usr/lib/dyld','usr/lib/dss_shim.dylib','usr/lib/windowserver_filter.dylib','usr/libexec/hao','usr/lib/hao/libhao.dylib',
        'usr/lib/hao/libhao_identity.dylib','usr/lib/hao/trusted-cdhashes','usr/lib/hao/stub-identities','usr/lib/hao/aot-list',
        'System/Library/LaunchDaemons/hao.aot.plist')]+[embed]
    return [p.name for p in need if not p.is_file() or not p.stat().st_size]
def kernel(build):
    f=BUILD/f'surface-ready-{build}'
    try:return json.loads((f/'build.json').read_text())['macos']==build and (f/'FLAT.BIN').exists() and (f/'install-to-efi.sh').exists()
    except (OSError,ValueError,KeyError):return False

def plan():
    version,build=running()
    try:new,error=latest(),None
    except Exception as e:new,error=None,f'{e}'
    out=dict(running=f'{version} ({build})',fixes=kernel(build),steps=[],next=None,build=build)
    if error:return out|dict(latest=None,error='Apple\'s list could not be read: '+error)
    out|=dict(latest=f"{new['version']} ({new['build']})",update=number(new['version'])>number(version))
    if not out['update']:return out
    size=new['size'];have=ipsw(new).stat().st_size if ipsw(new).exists() else 0
    missing=converted(new);gb=f'{size/1e9:.1f} GB'
    known=new['build'] in KNOWN_KERNELS
    done=[have==size,checked(new),not missing,kernel(new['build']),False]
    rows=[('download','Download from Apple',f'{have/1e9:.1f} of {gb}' if not done[0] else gb),
        ('verify','Check the download','Compared with Apple\'s checksum'),
        ('convert','Convert with Hao','All pieces are there; not started yet on this Mac' if done[2] else 'Not automatic yet. Missing: '+', '.join(missing[:3])),
        ('kernel','Build and patch the kernel','Trial build only; made again for the new copy' if done[3] else 'About 5 minutes' if known else 'This version needs a person to look at it first'),
        ('install','Install next to the present macOS','Not ready: switched off until it has worked once by hand')]
    able=dict(download=True,verify=done[0],convert=False,kernel=known and done[0],install=False)
    for (ident,title,note),ok in zip(rows,done):
        state='done' if ok else 'ready' if able[ident] else 'waiting'
        out['steps'].append(dict(id=ident,title=title,note=note,state=state))
        if state=='ready' and not out['next']:out['next']=ident
    return out

def download():
    new=latest(True);path=ipsw(new);path.parent.mkdir(parents=True,exist_ok=True)
    have=path.stat().st_size if path.exists() else 0
    if have==new['size']:return say(100,'Already downloaded')
    if have>new['size']:raise Stop(f'{path.name} is larger than Apple\'s file. Move it away first.')
    if have and time.time()-path.stat().st_mtime<30:raise Stop('Another program is downloading this file now. Let it finish.')
    if shutil.disk_usage(path.parent).free<ROOM:raise Stop('Not enough room: 90 GB must be free.')
    request=urllib.request.Request(new['url'],headers=AGENT|({'Range':f'bytes={have}-'} if have else {}))
    with urllib.request.urlopen(request,timeout=60) as r,path.open('ab') as f:
        if have and r.status!=206:raise Stop('Apple\'s server would not go on from where it stopped.')
        shown=0
        while chunk:=r.read(1<<20):
            f.write(chunk);have+=len(chunk)
            if time.time()-shown>1:shown=time.time();say(100*have/new['size'],f"{have/1e9:.1f} of {new['size']/1e9:.1f} GB")
    if have!=new['size']:raise Stop('The download stopped early. Press the button again to go on.')

def verify():
    new=latest();path=ipsw(new);total=path.stat().st_size;before=stamp(path);h=hashlib.sha1();done=shown=0
    if total!=new['size']:raise Stop('The download is not complete.')
    with path.open('rb',buffering=0) as f:
        while chunk:=f.read(8<<20):
            h.update(chunk);done+=len(chunk)
            if time.time()-shown>1:shown=time.time();say(100*done/total,f'{done/1e9:.1f} of {total/1e9:.1f} GB checked')
    if h.hexdigest()!=new['sha1'] or stamp(path)!=before:raise Stop('The file is not the one Apple lists. It was not deleted, but do not use it.')
    (STATE/f"checked-{new['build']}.json").write_text(json.dumps(before))

def build_kernel():
    new=latest()
    if new['build'] not in KNOWN_KERNELS:raise Stop(f"macOS {new['version']} has not been looked at yet.")
    plist=STATE/f"SystemVersion-{new['build']}.plist"
    for part in sorted((folder(new)/'mnt').glob('*/System/Library/CoreServices/SystemVersion.plist')):
        if plistlib.loads(part.read_bytes())['ProductBuildVersion']==new['build']:plist.write_bytes(part.read_bytes());break
    if not plist.exists():raise Stop('The new macOS is not unpacked yet.')
    say(5,'Building; this takes a few minutes')
    r=subprocess.run(['/bin/bash',ROOT/'tools/rebuild.sh',plist],stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    if r.returncode:raise Stop('The kernel build failed: '+(r.stdout.strip().split('\n') or ['?'])[-1][:200])

def main(args):
    if args==['plan']:print(json.dumps(plan()));return 0
    steps=dict(download=download,verify=verify,kernel=build_kernel)
    if len(args)==2 and args[0]=='run' and args[1] in steps:
        STATE.mkdir(parents=True,exist_ok=True)
        try:steps[args[1]]()
        except (Stop,OSError) as e:print(f'@@STOPPED {e}',flush=True);return 1
        say(100,'Done');return 0
    print(__doc__);return 2
if __name__=='__main__':sys.exit(main(sys.argv[1:]))

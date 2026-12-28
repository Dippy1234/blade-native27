#!/usr/bin/env python3
"""The translator's files for rootprobe/translator_files.h: hao's own files and one Intel slice for each ARM-only program.
python3 tools/translator_files.py OUT EMBED SYSTEM PACK     (hao's output folder, the slices with manifest.json, the macOS volume, the pack to write)"""
import hashlib,json,os,plistlib,struct,subprocess,sys,tempfile,zlib
from pathlib import Path
CRYPTEXES='System/Volumes/Preboot/Cryptexes/'
FILE,FOLDER,STUB=1,2,3;PAGE=4096;SLICE=1<<30
HEAD=struct.Struct('<8sIIQQQ');ENTRY=struct.Struct('<QQQQIIIIIIIIQ20sI')

def fnv(stub,b):
    h=0xcbf29ce484222325^int(stub)
    for c in b:h=((h^c)*0x100000001b3)&(1<<64)-1
    return h

def slice_facts(b):
    """(processor, its subtype, where the signature is, its size) of a thin Intel program."""
    magic,cpu,sub,kind,n,size=struct.unpack_from('<6I',b)
    if (magic,cpu,kind)!=(0xfeedfacf,0x01000007,2):raise ValueError('not an Intel program')
    at=32
    for _ in range(n):
        cmd,length=struct.unpack_from('<II',b,at)
        if cmd==0x1d:
            o,z=struct.unpack_from('<II',b,at+8)
            if o+z>len(b):raise ValueError('the signature is outside the file')
            return cpu,sub,o,z
        if length<8:raise ValueError('bad load command')
        at+=length
    raise ValueError('not signed')

# macOS's rule (AppleMobileFileIntegrity): a program with a driver's or system extension's permission may not have the two hao needs, and is
# killed at the start. rapportd (finds the owner's other devices, AirDrop) has this one for Apple's Broadcom Wi-Fi driver, which is not here.
# Shortcuts has the one for network filters (its action for VPN connections may miss it).
WITHOUT={'usr/libexec/rapportd':'com.apple.developer.driverkit.userclient-access',
         'System/Applications/Shortcuts.app/Contents/MacOS/Shortcuts':'com.apple.developer.networking.networkextension'}

def permissions(b):
    """What the thin program's signature lists: (identity, flags, size of its pages as a power of two, permissions)."""
    _,_,o,_=slice_facts(b);n=struct.unpack_from('>I',b,o+8)[0]
    at={k:o+v for k,v in (struct.unpack_from('>II',b,o+12+8*i) for i in range(n))};cd=at[0];name=cd+struct.unpack_from('>I',b,cd+20)[0]
    return b[name:b.index(0,name)].decode(),struct.unpack_from('>I',b,cd+12)[0],b[cd+39],plistlib.loads(b[at[5]+8:at[5]+struct.unpack_from('>I',b,at[5]+4)[0]])

def drop(b,key):
    """The slice signed again without one permission. Everything else stays."""
    name,flags,page,own=permissions(b);want={k:v for k,v in own.items() if k!=key}
    if len(want)!=len(own)-1 or flags!=0x10002:raise ValueError('not the slice this was made for')
    with tempfile.TemporaryDirectory() as d:
        f,e=Path(d,'slice'),Path(d,'list');f.write_bytes(b);e.write_bytes(plistlib.dumps(want))
        subprocess.run(['/usr/bin/codesign','-f','-s','-','-i',name,'-o','runtime','--entitlements',e,f],check=True,capture_output=True)
        subprocess.run(['/usr/bin/codesign','--verify','--strict',f],check=True,capture_output=True);new=f.read_bytes()
    if permissions(new)!=(name,flags,page,want):raise ValueError('signing changed something else')
    return new

def arm_facts(b):
    """(where Apple's own ARM part starts, its fingerprint as the kernel gives it, the kind of hash). macOS's programs look a running program up by these."""
    if b[:4]==b'\xcf\xfa\xed\xfe':parts=[(struct.unpack_from('<I',b,4)[0],0)]
    else:
        magic,n=struct.unpack_from('>II',b)
        if magic!=0xcafebabe or not 0<n<16:raise ValueError('not a program')
        parts=[struct.unpack_from('>I4xI',b,8+20*i) for i in range(n)]
    base=next(o for c,o in parts if c==0x0100000c);at=base+32
    for _ in range(struct.unpack_from('<I',b,base+16)[0]):
        cmd,length=struct.unpack_from('<II',b,at)
        if cmd==0x1d:sign=base+struct.unpack_from('<I',b,at+8)[0];break
        if length<8:raise ValueError('bad load command')
        at+=length
    else:raise ValueError('not signed')
    magic,_,n=struct.unpack_from('>III',b,sign);best=None
    if magic!=0xfade0cc0:raise ValueError('no signature')
    for i in range(n):
        slot,o=struct.unpack_from('>II',b,sign+12+8*i)
        if slot!=0 and not 0x1000<=slot<0x1005:continue
        o+=sign;magic,size=struct.unpack_from('>II',b,o);kind=b[o+37]
        if magic!=0xfade0c02 or kind not in (1,2,3,4):raise ValueError('unknown fingerprint')
        rank=(1,3,2,4).index(kind)                     # the kernel's order: SHA-1, SHA-256 cut short, SHA-256, SHA-384
        if best is None or rank>best[0]:best=(rank,hashlib.new({1:'sha1',4:'sha384'}.get(kind,'sha256'),b[o:o+size]).digest()[:20],kind)
    if best is None:raise ValueError('no fingerprint')
    return base,best[1],best[2]

def pack(files,stubs):
    """files: (path, mode, bytes, or None for a folder); stubs: (program's path, size of Apple's file, slice, arm_facts)."""
    rows=[];paths=bytearray();data=bytearray();seen={}
    def put(b):
        key=hashlib.sha256(b).digest()
        if key not in seen:data.extend(bytes(-len(data)%16));seen[key]=len(data);data.extend(b)
        return seen[key]
    def add(kind,path,mode,b,own=0,facts=(0,0,0,0),arm=(0,bytes(20),0)):
        name=path.encode();cpu,sub,sign,size=facts
        rows.append((fnv(kind==STUB,name),put(b),len(b),own,len(paths),len(name),kind,mode,sign,size,cpu,sub,*arm));paths.extend(name)
    for path,mode,b in files:add(FOLDER if b is None else FILE,path,mode,b or b'')
    for path,own,b,*arm in stubs:
        facts=slice_facts(b);head=struct.pack('>7I',0xcafebabe,1,facts[0],facts[1],SLICE,len(b),14)
        add(STUB,path,0o755,head+bytes(PAGE-len(head))+b,own,facts,arm)
    rows.sort()
    if len({r[0] for r in rows})!=len(rows):raise ValueError('two paths with one hash')
    base=HEAD.size+len(rows)*ENTRY.size;start=(base+len(paths)+15)//16*16
    return HEAD.pack(b'BLTRFS02',len(rows),0,base,start,start+len(data))+b''.join(ENTRY.pack(*r) for r in rows)+paths+bytes(start-base-len(paths))+data

def collect(out,embed,system):
    """system: the macOS volume the slices were made for. Its programs are read for their size and fingerprint."""
    files=[];folders={'usr/lib/hao/aot'}                       # has no files here: translator.c shows the finished translations in it
    for p in sorted(out.rglob('*')):
        rel=p.relative_to(out).as_posix()
        if not p.is_file() or not rel.startswith(('usr/lib/','usr/libexec/')):continue
        files.append((rel,0o755 if p.suffix in ('.dylib','.thunks') or rel in ('usr/lib/dyld','usr/libexec/hao') else 0o644,p.read_bytes()))
        parent=rel.rsplit('/',1)[0]
        while parent.startswith('usr/lib/hao'):folders.add(parent);parent=parent.rsplit('/',1)[0]
    files+=[(f,0o755,None) for f in sorted(folders)]
    # Apple's Intel plug-in for AirDrop's direct link, from macOS 26.7.3 (signature checked, 23 December; never published). translator.c, blade_tr_d2d.
    if plugin:=os.environ.get('BLADE_D2D'):
        b=Path(plugin).read_bytes()
        if hashlib.sha256(b).hexdigest()!='31b8b573ca29c91935ac2f8dc267ab2231730e0c5a936de4b75faf94137df099':raise ValueError('another awdl_d2d')
        files.append(('System/Library/PrivateFrameworks/DeviceToDeviceManager.framework/PlugIns/awdl_d2d.bundle/Contents/MacOS/awdl_d2d',0o755,b))
    # The keyboard filter for Intel (tools/keyboard_filter.sh). translator.c, blade_tr_keys_in.
    if keys:=os.environ.get('BLADE_KEYS'):
        b=Path(keys).read_bytes()
        if b[:8]!=bytes.fromhex('cffaedfe07000001') or b'IOHIDKeyboardFilterFactory' not in b:raise ValueError('not the Intel keyboard filter')
        files.append(('System/Library/HIDPlugins/IOHIDKeyboardFilter.plugin/Contents/MacOS/IOHIDKeyboardFilter',0o755,b))
    # Our filter for the trackpad's scrolling speed (keyboard/scroll_filter.cpp). translator.c, blade_tr_scroll_in.
    if scroll:=os.environ.get('BLADE_SCROLL'):
        b=Path(scroll).read_bytes()
        if b[:8]!=bytes.fromhex('cffaedfe07000001') or b'IOHIDPointerScrollFilterFactory' not in b:raise ValueError('not the Intel scroll filter')
        files.append(('System/Library/HIDPlugins/IOHIDPointerScrollFilter.plugin/Contents/MacOS/IOHIDPointerScrollFilter',0o755,b))
    stubs=[]
    for x in json.loads((embed/'manifest.json').read_text())['files']:
        b=(embed/x['stub']).read_bytes()
        if hashlib.sha256(b).hexdigest()!=x['stub_sha256']:raise ValueError('damaged slice for '+x['path'])
        if x['path'] in WITHOUT:b=drop(b,WITHOUT[x['path']])
        where=system/x['path']
        if x['path'].startswith(CRYPTEXES):where=Path(os.environ.get('BLADE_TRANSLATOR_CRYPTEXES','/'+CRYPTEXES))/x['path'][len(CRYPTEXES):]
        try:own=where.read_bytes()
        except OSError as problem:                             # it still starts, but macOS's checks of it fail as before
            print(f"translator: no fingerprint for {x['path']} ({problem.strerror})");stubs.append((x['path'],0,b,0,bytes(20),0));continue
        if hashlib.sha256(own).hexdigest()!=x['source_sha256']:raise ValueError('another version of '+x['path'])
        stubs.append((x['path'],len(own),b,*arm_facts(own)))
    return files,stubs

def build(folder):
    """The object with the packed files for the kernel. Empty unless BLADE_TRANSLATOR=OUT:EMBED:SYSTEM names hao's two folders and the macOS volume."""
    where=os.environ.get('BLADE_TRANSLATOR');b=packed=b''
    if where:
        out,embed,system=map(Path,where.split(':'));b=pack(*collect(out,embed,system));packed=zlib.compress(b,9)
        if zlib.decompress(packed)!=b:raise ValueError('packing failed')
    blob=folder/'translator.z';blob.write_bytes(packed)
    names=''.join(f'\t.private_extern _blade_translator_{n}\n\t.globl _blade_translator_{n}\n\t.p2align 4\n_blade_translator_{n}:\n\t{v}\n'
                  for n,v in (('packed',f'.long {len(packed)}'),('size',f'.long {len(b)}'),('pack',f'.incbin "{blob.resolve()}"\n\t.long 0')))
    (folder/'translator_pack.S').write_text('\t.section __TEXT,__const\n'+names+'\t.subsections_via_symbols\n')
    obj=folder/'translator_pack.o'
    subprocess.run(['clang','-target','x86_64-apple-macosx26.0','-c',folder/'translator_pack.S','-o',obj],check=True)
    print(f'translator: {len(packed)/1e6:.1f} MB for {len(b)/1e6:.1f} MB of files' if b else 'translator: not in this kernel')
    return obj

if __name__=='__main__':
    files,stubs=collect(*map(Path,sys.argv[1:4]))
    b=pack(files,stubs);Path(sys.argv[4]).write_bytes(b)
    print(f'{len(files)} files and folders, {len(stubs)} programs, {len(b)/1e6:.1f} MB, {len(zlib.compress(b,9))/1e6:.1f} MB compressed')

"""What the laptop's kernel carries for macOS: the Metal plugin with Mesa's Intel driver, two checks and the file that starts them.

rootprobe/darwin27/gpu_files.inc writes them to the Data volume once for each new version. The install step itself
writes only the boot partition.
"""
import hashlib,re,struct,subprocess,sys,zlib
from pathlib import Path
from inspect_macho import require
import metal_bundle

CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
MESA=Path('build/mesa/mbuild/src/intel/vulkan/libvulkan_intel.dylib')
FOLDER='/Library/Application Support/BladeGPU'
DRIVER=metal_bundle.BUNDLE+'/Frameworks/libvulkan_intel.dylib'
WAIT=75         # seconds after the start. Both checks passed on 20 December; switched off (Disabled), WindowServer has the GPU now
PLIST=f'''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>local.blade.gpu-check</string>
<key>ProgramArguments</key><array><string>{FOLDER}/gpu-check</string><string>{DRIVER}</string><string>{WAIT}</string><string>{FOLDER}/metal-check</string></array>
<key>RunAtLoad</key><true/>
<key>Disabled</key><true/>
<key>StandardOutPath</key><string>/Library/Logs/gpu-check.log</string>
<key>StandardErrorPath</key><string>/Library/Logs/gpu-check.log</string>
</dict></plist>
'''

TABLES=('_anv_instance_entrypoints','_anv_device_entrypoints','_gfx12_device_entrypoints','_vk_common_device_entrypoints')

def pointers(data):
    """Every place dyld will write an address to, by file offset, and the 64-bit segments."""
    u=lambda f,o:struct.unpack_from('<'+f,data,o)
    o,segments,fix=32,[],None
    for _ in range(u('I',16)[0]):
        command,size=u('II',o)
        if command==0x19:segments.append(u('QQQQ',o+24))
        if command==0x80000034:fix=u('I',o+8)[0]
        o+=size
    starts,found=fix+u('I',fix+4)[0],set()
    for i in range(u('I',starts)[0]):
        if not (at:=u('I',starts+4+4*i)[0]):continue
        _,page,kind,_,_,pages=u('IHHQIH',starts+at)
        require(kind in (2,6))
        for n in range(pages):
            x=u('H',starts+at+22+2*n)[0]
            while x!=0xffff:
                found.add(segments[i][2]+n*page+x)
                step=(u('Q',segments[i][2]+n*page+x)[0]>>51&0xfff)*4
                if not step:break
                x+=step
    return found,segments

def clear_missing(driver):
    """lld turns the empty entries of Mesa's function tables into the library's own start. Make them empty again."""
    said=subprocess.run([sys.executable,'-I','tools/fixnulls.py',driver],check=True,capture_output=True,text=True).stdout.strip()
    data=driver.read_bytes()
    found,segments=pointers(data)
    names=dict((l.split()[2],int(l.split()[0],16)) for l in subprocess.check_output(['llvm-nm',MESA],text=True).splitlines() if len(l.split())==3)
    for table in TABLES:
        at=names[table]
        base,_,offset,_=next(s for s in segments if s[0]<=at<s[0]+s[1])
        words=[(offset+at-base+8*i,struct.unpack_from('<Q',data,offset+at-base+8*i)[0]) for i in range(40)]
        empty=[w for p,w in words if p not in found]
        require(not any(empty) and all(w&0xfffffffff for p,w in words if p in found))
    require(int(said.split()[0])>9000)
    return said

# Mesa asks libdrm which chip it is on. Our stand-in for that (xf86drm in the library) answers with the Blade's, 8086:9a60 (UHD, GT1),
# in one place: movl $0x9a608086,0x5e(%rax). The Surface has 8086:9a49 (Iris Xe, GT2). fixnulls.py renews the signature after it.
CHIP=bytes.fromhex('c7405e')
BLADE_CHIP,SURFACE_CHIP=0x9a608086,0x9a498086

def for_chip(data,surface):
    old=CHIP+BLADE_CHIP.to_bytes(4,'little')
    require(data.count(old)==1 and data.count(BLADE_CHIP.to_bytes(4,'little'))==1)
    return data.replace(old,CHIP+SURFACE_CHIP.to_bytes(4,'little')) if surface else data

# Mesa 26.3.1 gives every program about ten pools of 2 MB, and slabs of 2 MB for small buffers, on chips of our age. 38 programs held
# some 800 MB that way (2026-12-22). Offsets in our build, which has its code at file offset 0 onwards:
#   anv_state_pool_init     the 2 MB minimum is for version 110 and up; ours is 120, now 127 and up: a pool starts with what it asks for
#   anv_device_alloc_bo     a buffer of 1 MB or more is rounded up to 2 MB steps. Now from 2 MB. NEEDED with the first one: a pool grows by
#                           doubling at fixed addresses, and its 1 MB piece at 1 MB would otherwise reach over the piece at 2 MB
#   anv_bo_vma_alloc_or_close   the same limit for 2 MB steps in the address
#   anv_slab_alloc          slabs of at least 256 KB. Slabs and pools are never taken from slabs (flags 0x400000 and 0x20)
POOLS=((0x9d4c,'8379086e440f4ce0','8379087f440f4ce0'),
       (0xb591,'4981fd000010007226','4981fd000020007226'),
       (0xc39c,'49817e4000001000720e','49817e4000002000720e'),
       (0x7349c,'3d01002000ba000020000f43d0','3d01000400ba000004000f43d0'))

def small_pools(data):
    data=bytearray(data)
    for at,old,new in POOLS:
        old,new=bytes.fromhex(old),bytes.fromhex(new)
        require(len(old)==len(new) and data[at:at+len(old)]==old)
        data[at:at+len(new)]=new
    return bytes(data)

# Mesa gives memory from outside (every picture of the window system) cache number 61, meant for pictures the screen chip reads itself.
# Intel's table calls it a "HW Special Case (Displayable)", so our own setting for it (rootprobe/gpu/engine.h) may not count. Here the processor
# copies every picture to the screen, so it gets number 2, as all other memory. In Mesa numbers are doubled; the table is, in order: ours,
# from outside, not cached, shaders'. (isl_device_setup_mocs)
CACHES=(0xa818e0,struct.pack('<4I',2<<1,61<<1,3<<1,48<<1),struct.pack('<4I',2<<1,2<<1,3<<1,48<<1))

def shared_pictures(data):
    at,old,new=CACHES
    require(data.count(old)==1 and data[at:at+16]==old)
    return data[:at]+new+data[at+16:]

def for_safari(data):
    """Mesa's door to the kernel opens /dev/null for reading and writing, only to have a file number to go by. Safari's graphics program
    (com.apple.WebKit.GPU) may not, and so found no GPU. It may read /usr/lib, as every program may: open that, for reading."""
    data=bytearray(data);code=b'\xbe\x02\x00\x00\x01\x31\xc0\xe8'                    # mov esi, O_RDWR|O_CLOEXEC; xor eax, eax; call open
    text=data.find(b'/dev/null\0');require(text>0 and data.count(b'/dev/null\0')==1)
    places=[m.start() for m in re.finditer(re.escape(code),data) if data[m.start()-7:m.start()-4]==b'\x48\x8d\x3d'
            and m.start()+struct.unpack_from('<i',data,m.start()-4)[0]==text]
    require(len(places)==1)
    data[places[0]+1]=0;data[text:text+10]=b'/usr/lib\0\0'
    return bytes(data)

def signed(*files):
    """macOS stops a program that loads a file changed after it was signed, and the whole desktop loads these. A build with one is no build."""
    if sys.platform!='darwin':return
    for f in files:require(subprocess.run(['/usr/bin/codesign','--verify',f]).returncode==0)

def build(folder,surface=False):
    """Compiles and packs. Returns the object to link."""
    driver,check=folder/'libvulkan_intel.dylib',folder/'gpu-check'
    driver.write_bytes(for_safari(for_chip(shared_pictures(small_pools(MESA.read_bytes())),surface)))     # before the signature is renewed (strip, fixnulls.py)
    started=[metal_bundle.start_plugin(folder),metal_bundle.start_check(folder)]
    subprocess.run(['llvm-strip','-x',driver],check=True)
    print(clear_missing(driver))
    subprocess.run([CLANG,'-O2','-Wall','-Wextra','-Werror','-Ibuild/mesa/src/include','-framework','IOKit','-o',check,'gpucheck/gpu_check.c'],check=True)
    require(all([p.wait()==0 for p in started]))
    signed(driver,check,folder/'BladeMetal',folder/'metal-check',*(Path('private/metal')/n for n in metal_bundle.LIBRARIES),Path(metal_bundle.OURS[0]))
    bundle=metal_bundle.BUNDLE
    files=[(DRIVER,0o755,driver.read_bytes()),
           *((f'{bundle}/Frameworks/{n}',0o755,metal_bundle.library(n)) for n in metal_bundle.LIBRARIES),
           (f'{bundle}/MacOS/BladeMetal',0o755,(folder/'BladeMetal').read_bytes()),
           (f'{FOLDER}/gpu-check',0o755,check.read_bytes()),(f'{FOLDER}/metal-check',0o755,(folder/'metal-check').read_bytes()),
           (f'{bundle}/Info.plist',0o644,metal_bundle.info()),
           ('/Library/LaunchDaemons/local.blade.gpu-check.plist',0o644,PLIST.encode())]
    for _,mode,data in files:
        require(mode==0o644 or data[:4]==b'\xcf\xfa\xed\xfe' and data[4:8]==b'\x07\0\0\x01')
    version=hashlib.sha256(repr([(p,m,hashlib.sha256(d).hexdigest()) for p,m,d in files]).encode()).hexdigest()
    asm=['\t.section __TEXT,__const']
    header=[f'#define BLADE_GPU_VERSION "{version}"',f'#define BLADE_GPU_FOLDER "/System/Volumes/Data{FOLDER}"','static const struct blade_gpu_file blade_gpu_files[] = {']
    folders=sorted({str(p) for f,_,_ in files for p in Path(f).parents if len(p.parts)>2},key=lambda p:(p.count('/'),p))
    for i,(path,mode,data) in enumerate(files):
        packed=zlib.compress(data,9)
        require(zlib.decompress(packed)==data)
        blob=folder/f'gpu{i}.z';blob.write_bytes(packed)
        asm+=[f'\t.private_extern _blade_gpu_file{i}',f'\t.globl _blade_gpu_file{i}','\t.p2align 4',f'_blade_gpu_file{i}:',f'\t.incbin "{blob.resolve()}"']
        header.insert(0,f'extern const unsigned char blade_gpu_file{i}[];')
        header.append(f'\t{{"/System/Volumes/Data{path}", blade_gpu_file{i}, {len(packed)}, {len(data)}, 0{mode:o}}},')
    (folder/'gpu_payload.h').write_text('\n'.join(header+['};','static const char *const blade_gpu_folders[] = {',*(f'\t"/System/Volumes/Data{p}",' for p in folders),'};'])+'\n')
    (folder/'gpu_payload.S').write_text('\n'.join(asm)+'\n\t.subsections_via_symbols\n')
    obj=folder/'gpu_payload.o'
    subprocess.run(['clang','-target','x86_64-apple-macosx26.0','-c',folder/'gpu_payload.S','-o',obj],check=True)
    return obj

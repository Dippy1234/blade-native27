"""The Surface Laptop Studio's own input drivers, as they run in the owner's macOS 26 there (copied from their OpenCore EFI,
private/surface/EFI, settings files left out): BigSurface 1.1.1 for the keyboard and touchpad through the Surface Aggregator
(VoodooSerial drives the UART 8086:A0A8 it is on), and the owner's SurfaceTHC 0.5.0 for the touch screen (8086:A0D0).
VoodooInput comes from BigSurface itself, the same one that works there; VoodooI2C is not in a Surface collection."""
import hashlib,plistlib,shutil,struct
from pathlib import Path
from inspect_macho import inspect,require

FOLDER=Path('private/surface/EFI/OC/Kexts')
KEXTS={
    'BigSurface-SLS1.kext/Contents/PlugIns/VoodooSerial.kext':'f48732b6',
    'BigSurface-SLS1.kext/Contents/PlugIns/VoodooInput.kext':'ae2f33e8',
    'BigSurface-SLS1.kext':'8776b96a',
    'BigSurface-SLS1.kext/Contents/PlugIns/BigSurfaceHIDDriver.kext':'422344e5',
    'SurfaceTHC050.kext':'68b12f9c'}

# Click pressure (owner, 2026-12-21: "have to press it really hard"). BigSurfaceHIDDriver's VoodooI2CNativeEngine::
# forceThreshold() picks Light/Medium/Firm from a table of three numbers in __TEXT,__const; on the Surface a resting finger
# peaks near 138 and the owner's clicks near 436 against Medium 400. The copy in build/ gets a lower table; the original
# stays untouched and is checked by its digest first.
CLICK_AT=34900                      # file offset of forceThreshold()::levels (vm 0x8854, section offset 34900)
CLICK_OLD=(380,400,420)
CLICK_NEW=(150,180,230)               # 170/210/260 on 2026-12-21: "still slightly harder"
PATCHED=Path('build/surface-kexts')
HID='BigSurface-SLS1.kext/Contents/PlugIns/BigSurfaceHIDDriver.kext'

def lighter_click():
    target=PATCHED/HID
    if target.exists():shutil.rmtree(target)
    shutil.copytree(FOLDER/HID,target,symlinks=True)
    program=target/'Contents/MacOS/BigSurfaceHIDDriver'
    data=bytearray(program.read_bytes())
    require(struct.unpack_from('<3I',data,CLICK_AT)==CLICK_OLD and data.count(struct.pack('<3I',*CLICK_OLD))==1)
    struct.pack_into('<3I',data,CLICK_AT,*CLICK_NEW)
    program.write_bytes(data)
    return target

def bundles():
    rows=[]
    for name,digest in KEXTS.items():
        bundle=FOLDER/name
        info=plistlib.loads((bundle/'Contents/Info.plist').read_bytes())
        program=bundle/'Contents/MacOS'/info['CFBundleExecutable']
        require(not program.is_symlink() and hashlib.sha256(program.read_bytes()).hexdigest().startswith(digest))
        data=inspect(str(program))
        require(any(s.get('arch')=='x86_64' and s.get('filetype')==11 for s in data.get('slices',[data])))
        if name==HID:
            bundle=lighter_click()
            data=inspect(str(bundle/'Contents/MacOS'/info['CFBundleExecutable']))
        rows.append((bundle,info['CFBundleIdentifier'],dict(path=name+'/Contents/Info.plist',state='Intel slice',
            dependencies=info['OSBundleLibraries'],version=info['CFBundleVersion'],sha256=data['sha256'])))
    return rows

if __name__=='__main__':
    for row in bundles():print(row[1],row[2]['version'])

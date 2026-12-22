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

# Disassembly of VoodooI2CNativeEngine::handleInterruptReport proved forceThreshold()::levels is SecondClickThreshold
# (Force Click / deep press), NOT normal click. Lowering it to 155 turned 100% of normal clicks into Force Clicks (0xFF),
# causing macOS to drop >50% of clicks. Keep the original (380, 400, 420) Force Click table intact.
CLICK_AT=34900                      # file offset of forceThreshold()::levels (vm 0x8854, section offset 34900)
CLICK_OLD=(380,400,420)
CLICK_NEW=(380,400,420)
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

# SurfaceTHC sends two to four fingers to its VoodooInput client, but holds one finger back and gives it to a mouse of its
# own. Both comparisons with 2 become 1, so every touch goes to the client: BladeTouch (touch/kext), a real touch screen.
THC='SurfaceTHC050.kext'
THC_ONE_FINGER=((0x23b4,'837dec0272'),(0x27cc,'837dc8027c'))   # sendContacts, gesture: cmpl $2,count ; jb / jl

# The panel's SPI word is 0x0de3a3e8 in some starts and 0x0de323e8 in others (27.3.1, 2026-12-22): bit 15, which Linux's ithc
# driver gives no meaning. SurfaceTHC refused the second. Now it compares the low byte: read modes and clock, all it relies on.
THC_SPI=(0x156b,'817dc8e8a3e30d','807dc8e80f1f00')            # readPanel: cmpl $0xde3a3e8,spi  ->  cmpb $0xe8,spi ; nop

def every_finger():
    target=PATCHED/THC
    if target.exists():shutil.rmtree(target)
    shutil.copytree(FOLDER/THC,target,symlinks=True)
    program=target/'Contents/MacOS/SurfaceTHC'
    data=bytearray(program.read_bytes())
    for at,old in THC_ONE_FINGER:
        require(data[at:at+5]==bytes.fromhex(old))
        data[at+3]=1
    at,old,new=THC_SPI
    require(data[at:at+7]==bytes.fromhex(old) and data[at+7]==0x75)
    data[at:at+7]=bytes.fromhex(new)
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
        if name==THC:
            bundle=every_finger()
            data=inspect(str(bundle/'Contents/MacOS'/info['CFBundleExecutable']))
        rows.append((bundle,info['CFBundleIdentifier'],dict(path=name+'/Contents/Info.plist',state='Intel slice',
            dependencies=info['OSBundleLibraries'],version=info['CFBundleVersion'],sha256=data['sha256'])))
    return rows

if __name__=='__main__':
    for row in bundles():print(row[1],row[2]['version'])

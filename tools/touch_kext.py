"""Builds BladeTouch (touch/kext): the Surface's screen as a real touch screen for macOS 27's direct touch.
WindowServer ties a touch screen to a display by the display's UUID. It is read from build/surface-install/display-uuid
(not in git: it belongs to one screen). It comes from CGDisplayCreateUUIDFromDisplayID on the Surface.
macOS 27.3.1 (26C91) names the same screen FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF, so a kernel for it carries that."""
import hashlib,os,plistlib,shutil,subprocess,sys,uuid
from pathlib import Path
from inspect_macho import inspect,require

KEXTS=Path.home()/'xnulinux/x86/kexts'
UUID=Path('build/surface-install/display-uuid')
IDENT='local.blade.BladeTouch'
NAMELESS={'26C91':'FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF'}      # macOS builds that give our screen this ID

def display_id():
    about=os.environ.get('BLADE_OS_PLIST')
    build=plistlib.loads(Path(about).read_bytes())['ProductBuildVersion'] if about else ''
    return NAMELESS.get(build) or str(uuid.UUID(UUID.read_text().strip())).upper()

def display_ids(first):
    """macOS (CoreDisplay, set_device_transfer) gives a screen the MD5 of a UUID that another screen has already. Two outside slots: three possible ones."""
    ids=[uuid.UUID(first)]
    for _ in range(2):ids.append(uuid.UUID(bytes=hashlib.md5(ids[-1].bytes).digest()))
    return [str(i).upper() for i in ids]

def info(display):
    family={'CFBundleIdentifier':'com.apple.iokit.IOHIDFamily','IOClass':'IOHIDEventDriver','IOProviderClass':'IOHIDInterface',
        'IOPropertyMatch':{'Manufacturer':'Blade','Product':'Surface Touch Screen'},'IOProbeScore':10000,'HIDDefaultBehavior':'',
        'DigitizerCollectionDispatch':True,'Built-In':True,'displayUUID':display}
    twins={f'BladeTouch event driver {n}':{**family,'IOPropertyMatch':{'Manufacturer':'Blade','Product':f'Surface Touch Screen {n}'},'displayUUID':i}
        for n,i in enumerate(display_ids(display)[1:],2)}
    return {'CFBundleExecutable':'BladeTouch','CFBundleIdentifier':IDENT,'CFBundleInfoDictionaryVersion':'6.0','CFBundleName':'BladeTouch',
        'CFBundlePackageType':'KEXT','CFBundleShortVersionString':'0.1.0','CFBundleVersion':'0.1.0','OSBundleRequired':'Root',
        'IOKitPersonalities':{
            'BladeTouch':{'CFBundleIdentifier':IDENT,'IOClass':'BladeTouch','IOProviderClass':'SurfaceTHC','IOProbeScore':10000},
            'BladeTouch event driver':family,**twins},
        'OSBundleLibraries':{'com.apple.iokit.IOHIDFamily':'2.0.0',**{f'com.apple.kpi.{k}':'18.0.0' for k in
            ('bsd','iokit','libkern','mach','private','unsupported')}}}

def kext(folder):
    """Returns its row for collection_probe.build(own=...)."""
    display=display_id()
    source=Path(folder)/'BladeTouch.source'
    shutil.copytree('touch/kext',source)
    about=info(display)
    (source/'Info.plist').write_bytes(plistlib.dumps(about))
    llvm=str(Path(shutil.which('clang')).parent) if sys.platform=='darwin' else '/usr/bin'
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,
        env=dict(os.environ,LLVM21_BIN=llvm,DVM=str(Path.home()/'w/dvm')))
    bundle=Path(folder)/'BladeTouch.kext'
    data=inspect(str(bundle/'Contents/MacOS/BladeTouch'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,IDENT,dict(path='BladeTouch.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

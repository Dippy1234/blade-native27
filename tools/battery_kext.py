"""Builds BladeBattery (battery/kext): the Surface's battery for macOS and the fan's mode, through BigSurface."""
import os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

KEXTS=Path.home()/'xnulinux/x86/kexts'
IDENT='local.blade.BladeBattery'

def info():
    return {'CFBundleExecutable':'BladeBattery','CFBundleIdentifier':IDENT,'CFBundleInfoDictionaryVersion':'6.0','CFBundleName':'BladeBattery',
        'CFBundlePackageType':'KEXT','CFBundleShortVersionString':'0.1.0','CFBundleVersion':'0.1.0','OSBundleRequired':'Root',
        'IOKitPersonalities':{'BladeBattery':{'CFBundleIdentifier':IDENT,'IOClass':'BladeBattery','IOProviderClass':'SurfaceSerialHubDriver',
            'IOMatchCategory':'BladeBattery'},
        # its own driver beside the battery's: if the fan's part fails, the battery stays
        'BladeFan':{'CFBundleIdentifier':IDENT,'IOClass':'BladeFan','IOProviderClass':'SurfaceSerialHubDriver','IOMatchCategory':'BladeFan'}},
        'OSBundleLibraries':{'com.xavier.BigSurface':'1.0',**{f'com.apple.kpi.{k}':'18.0.0' for k in
            ('bsd','iokit','libkern','mach','private','unsupported')}}}

def kext(folder):
    """Returns its row for collection_probe.build(own=...)."""
    source=Path(folder)/'BladeBattery.source'
    shutil.copytree('battery/kext',source)
    about=info()
    (source/'Info.plist').write_bytes(plistlib.dumps(about))
    llvm=str(Path(shutil.which('clang')).parent) if sys.platform=='darwin' else '/usr/bin'
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,
        env=dict(os.environ,LLVM21_BIN=llvm,DVM=str(Path.home()/'w/dvm')))
    bundle=Path(folder)/'BladeBattery.kext'
    data=inspect(str(bundle/'Contents/MacOS/BladeBattery'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,IDENT,dict(path='BladeBattery.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

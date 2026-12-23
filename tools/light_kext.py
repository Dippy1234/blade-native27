"""Builds BladeLight (light/kext): the Surface's ambient light sensor, read from its controller through BigSurface."""
import os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

KEXTS=Path.home()/'xnulinux/x86/kexts'
IDENT='local.blade.BladeLight'

def info():
    return {'CFBundleExecutable':'BladeLight','CFBundleIdentifier':IDENT,'CFBundleInfoDictionaryVersion':'6.0','CFBundleName':'BladeLight',
        'CFBundlePackageType':'KEXT','CFBundleShortVersionString':'0.1.0','CFBundleVersion':'0.1.0','OSBundleRequired':'Root',
        'IOKitPersonalities':{'BladeLight':{'CFBundleIdentifier':IDENT,'IOClass':'BladeLight','IOProviderClass':'SurfaceSerialHubDriver',
            'IOMatchCategory':'BladeLight'}},
        'OSBundleLibraries':{'com.xavier.BigSurface':'1.0','com.apple.iokit.IOHIDFamily':'2.0.0',**{f'com.apple.kpi.{k}':'18.0.0' for k in
            ('bsd','iokit','libkern','mach','private','unsupported')}}}

def kext(folder):
    """Returns its row for collection_probe.build(own=...)."""
    source=Path(folder)/'BladeLight.source'
    shutil.copytree('light/kext',source)
    (source/'include-dirs').write_text(str((source/'include').resolve())+'\n')
    about=info()
    (source/'Info.plist').write_bytes(plistlib.dumps(about))
    llvm=str(Path(shutil.which('clang')).parent) if sys.platform=='darwin' else '/usr/bin'
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,
        env=dict(os.environ,LLVM21_BIN=llvm,DVM=str(Path.home()/'w/dvm')))
    bundle=Path(folder)/'BladeLight.kext'
    data=inspect(str(bundle/'Contents/MacOS/BladeLight'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,IDENT,dict(path='BladeLight.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

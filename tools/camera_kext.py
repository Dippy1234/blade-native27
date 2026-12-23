"""Builds BladeCamera (camera/kext): the label macOS's camera program looks for on a USB camera."""
import os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

KEXTS=Path.home()/'xnulinux/x86/kexts'
IDENT='local.blade.BladeCamera'
# The same labels Apple's com.apple.DriverKit-UVCUserService gives an ordinary external camera (27.3.1).
LABELS={'CameraAssistantBundleID':'com.apple.cmio.uvcassistantextension','CameraBundleIDPublished':True,
    'CameraAssistantConfiguration':{'UVCCameraHideControls':[{'UVCControlEntityType':3}]}}

def info():
    return {'CFBundleExecutable':'BladeCamera','CFBundleIdentifier':IDENT,'CFBundleInfoDictionaryVersion':'6.0','CFBundleName':'BladeCamera',
        'CFBundlePackageType':'KEXT','CFBundleShortVersionString':'0.1.0','CFBundleVersion':'0.1.0','OSBundleRequired':'Root',
        'IOKitPersonalities':{'BladeCamera':{'CFBundleIdentifier':IDENT,'IOClass':'BladeCamera','IOProviderClass':'IOUSBHostInterface',
            'IOMatchCategory':'BladeCamera','idVendor':0x045e,'idProduct':0x0c1e,'bConfigurationValue':'*','bInterfaceNumber':'*',
            'bInterfaceClass':14,'bInterfaceSubClass':'*',
            'BladeCameraLabels':LABELS}},
        'OSBundleLibraries':{'com.apple.iokit.IOUSBHostFamily':'1.2',**{f'com.apple.kpi.{k}':'18.0.0' for k in
            ('bsd','iokit','libkern','mach','private','unsupported')}}}

def kext(folder):
    """Returns its row for collection_probe.build(own=...)."""
    source=Path(folder)/'BladeCamera.source'
    shutil.copytree('camera/kext',source)
    about=info()
    (source/'Info.plist').write_bytes(plistlib.dumps(about))
    llvm=str(Path(shutil.which('clang')).parent) if sys.platform=='darwin' else '/usr/bin'
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,
        env=dict(os.environ,LLVM21_BIN=llvm,DVM=str(Path.home()/'w/dvm')))
    bundle=Path(folder)/'BladeCamera.kext'
    data=inspect(str(bundle/'Contents/MacOS/BladeCamera'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,IDENT,dict(path='BladeCamera.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

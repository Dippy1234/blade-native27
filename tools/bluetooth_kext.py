"""Builds BladeBluetooth (bluetooth/kext): random addresses for Intel's Bluetooth chip. It drives no device; the collection sends
IOUSBHostDevice::deviceRequest through it (HOOK)."""
import os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

KEXTS=Path.home()/'xnulinux/x86/kexts'
IDENT='local.blade.BladeBluetooth'
HOOK=('com.apple.iokit.IOUSBHostFamily:__ZN15IOUSBHostDevice13deviceRequestEP9IOServiceRN11StandardUSB13DeviceRequestEPvP18IOMemoryDescriptorRjP19IOUSBHostCompletionj'
      '=_blade_bt_request,_blade_bt_request_original',)

def info():
    return {'CFBundleExecutable':'BladeBluetooth','CFBundleIdentifier':IDENT,'CFBundleInfoDictionaryVersion':'6.0','CFBundleName':'BladeBluetooth',
        'CFBundlePackageType':'KEXT','CFBundleShortVersionString':'0.1.0','CFBundleVersion':'0.1.0','OSBundleRequired':'Root',
        'OSBundleLibraries':{f'com.apple.kpi.{k}':'18.0.0' for k in ('bsd','iokit','libkern','mach','private','unsupported')}}

def kext(folder):
    """Returns its row for collection_probe.build(own=...)."""
    source=Path(folder)/'BladeBluetooth.source'
    shutil.copytree('bluetooth/kext',source)
    about=info()
    (source/'Info.plist').write_bytes(plistlib.dumps(about))
    llvm=str(Path(shutil.which('clang')).parent) if sys.platform=='darwin' else '/usr/bin'
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,
        env=dict(os.environ,LLVM21_BIN=llvm,DVM=str(Path.home()/'w/dvm')))
    bundle=Path(folder)/'BladeBluetooth.kext'
    data=inspect(str(bundle/'Contents/MacOS/BladeBluetooth'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,IDENT,dict(path='BladeBluetooth.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

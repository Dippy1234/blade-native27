"""Builds BladeThunder (thunder/kext), and Apple's Thunderbolt drivers' rule for this laptop's chip: only after `tools/thunderbolt.sh start`."""
import os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

KEXTS=Path.home()/'xnulinux/x86/kexts'
IDENT='local.blade.BladeThunder'
CHIP='0x9a1b8086'
# Apple's own, from ROOT (collection_probe.py). The second is loaded as the first's library.
APPLE=('AppleThunderboltNHI','IOThunderboltFamily')
LOGS=('com.apple.driver.AppleThunderboltNHI','com.apple.iokit.IOThunderboltFamily')
# Apple's Ice Lake class: Linux drives 8086:8a0d/8a17 and 9a1b with the same steps (icl_nhi_ops). IOPropertyMatch: the hand switch.
RULE={'BladeThunderbolt':{'CFBundleIdentifier':LOGS[0],'IOClass':'AppleThunderboltHALType4','IOProviderClass':'IOPCIDevice','IOPCIMatch':CHIP,
    'IOPropertyMatch':{'blade-thunder':True},'IOPCITunnelCompatible':True,'IOPCIUseDeviceMapper':True}}

def info():
    return {'CFBundleExecutable':'BladeThunder','CFBundleIdentifier':IDENT,'CFBundleInfoDictionaryVersion':'6.0','CFBundleName':'BladeThunder',
        'CFBundlePackageType':'KEXT','CFBundleShortVersionString':'0.1.0','CFBundleVersion':'0.1.0','OSBundleRequired':'Root',
        'IOKitPersonalities':{'BladeThunder':{'CFBundleIdentifier':IDENT,'IOClass':'BladeThunder','IOProviderClass':'IOPCIDevice','IOPCIMatch':CHIP,
            'IOMatchCategory':'BladeThunder'}},
        'OSBundleLibraries':{'com.apple.iokit.IOPCIFamily':'2.9',**{f'com.apple.kpi.{k}':'18.0.0' for k in
            ('bsd','iokit','libkern','mach','private','unsupported')}}}

def kext(folder):
    """Returns its row for collection_probe.build(own=...)."""
    source=Path(folder)/'BladeThunder.source'
    shutil.copytree('thunder/kext',source);shutil.copy('rootprobe/gpu/supply.h',source)
    about=info()
    (source/'Info.plist').write_bytes(plistlib.dumps(about))
    llvm=str(Path(shutil.which('clang')).parent) if sys.platform=='darwin' else '/usr/bin'
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,
        env=dict(os.environ,LLVM21_BIN=llvm,DVM=str(Path.home()/'w/dvm')))
    bundle=Path(folder)/'BladeThunder.kext'
    data=inspect(str(bundle/'Contents/MacOS/BladeThunder'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,IDENT,dict(path='BladeThunder.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

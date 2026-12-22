"""Read-only provider graph for the Blade's observed USB root path."""
from pathlib import Path
import json,plistlib
from inspect_macho import inspect

# AppleRTC is left out: it writes CMOS, and the Blade hides its ACPI device. See rootprobe/blade_clock.inc.
# Matched by IOKit service personalities, not necessarily linked by OSBundleLibraries.
BOOT_PROVIDERS=('AppleACPIPlatform','AppleAPIC','AppleHPET','AppleUSBXHCIPCI',
                'AppleUSBHostCompositeDevice','IOUSBMassStorageDriver','IOSCSIArchitectureModelFamily',
                'IOSCSIBlockCommandsDevice','IOStorageFamily','apfs','AppleFileSystemDriver',
                'pthread','AppleFSCompressionTypeZlib','AppleFSCompressionTypeDataless',
                'AppleSMBIOS','Sandbox','Quarantine','AppleSystemPolicy','AppleUSBHostPlatformProperties',
                'IOHIDFamily','IOUSBHostHIDDevice')
# What macOS's own services and WindowServer look for once launchd runs. Not needed to mount the root.
DESKTOP_PROVIDERS=('AppleKeyStore','AppleCredentialManager','AppleSEPManager','EndpointSecurity','IOSurface',
                   'IOGraphicsFamily','IOAcceleratorFamily2','AppleGPUWrangler','AppleGraphicsDeviceControl',
                   'IONetworkingFamily','IOSkywalkFamily','IOAudioFamily','HFS','HFSEncodings','lifs','ALF',
                   # The last four are Apple's trackpad driver, the rules and the click motor's driver; VoodooInput
                   # poses as Apple's model 641 (Blade) or 626 (Surface BigSurface, matched by AppleTopCaseActuatorHIDDriver).
                   'AppleInputDeviceSupport','AppleMultitouchDriver','AppleTopCaseHIDEventDriver','AppleTopCaseDriverV2','AppleTopCaseActuatorHIDDriver','AppleActuatorDriver',
                   'IOSerialFamily',
                   # The second one drives mice and the keyboard's extra interfaces; the first only boot keyboards.
                   'IOHIDEventDriver','IOUSBHostHIDDeviceSafeBoot','IOHIDEventDriverSafeBoot','IOHIDSystem','IOHIDUserClient','IOBluetoothFamily',
                   # For the BE200 card (wireless_kexts.py).
                   'IO80211Family','corecapture')
def scan(root,hao=False,extra=()):
    index={}
    for path in root.rglob('*.kext/Contents/Info.plist'):
        if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(root.resolve()):continue
        try:info=plistlib.loads(path.read_bytes())
        except (ValueError,plistlib.InvalidFileException):continue
        if 'CFBundleIdentifier' in info:index.setdefault(info['CFBundleIdentifier'],[]).append((path,info))
    # A few kexts, IOGraphicsFamily among them, keep Info.plist and the program directly in the bundle.
    flat=[p for p in root.rglob('*.kext/Info.plist') if not p.is_symlink() and p.resolve().is_relative_to(root.resolve())]
    for path in flat if extra else ():
        info=plistlib.loads(path.read_bytes())
        if 'CFBundleIdentifier' in info:index.setdefault(info['CFBundleIdentifier'],[]).append((path,info))
    graph={}
    def visit(key):
        if key in graph:return
        if key.startswith('com.apple.kpi.'):
            graph[key]=dict(state='kernel interface required')
            return
        hits=index.get(key,[])
        if len(hits)!=1:
            graph[key]=dict(state='missing' if not hits else 'ambiguous')
            return
        path,info=hits[0]
        deps=info.get('OSBundleLibraries_x86_64',info.get('OSBundleLibraries',{}))
        entry=graph[key]=dict(path=str(path.relative_to(root)),dependencies=deps,version=info.get('CFBundleVersion'),required=info.get('OSBundleRequired'))
        exe=info.get('CFBundleExecutable')
        entry['state']='plist only'
        if exe:
            entry['state']='executable absent'
            binary=path.parent/'MacOS'/exe if path.parent.name=='Contents' else path.parent/exe
            if binary.is_file() and not binary.is_symlink() and binary.resolve().is_relative_to(root.resolve()):
                data=inspect(str(binary))
                entry['sha256']=data['sha256']
                entry['state']='Intel slice' if any(s.get('arch')=='x86_64' and s.get('filetype')==11 for s in data.get('slices',[data])) else 'no confirmed Intel kext'
        if key.endswith('.AppleUSBXHCIPCI'):
            entry['pci_class']=info.get('IOKitPersonalities',{}).get('AppleUSBXHCIPCI',{}).get('IOPCIClassMatch')
        for dep in deps:visit(dep)
    for name in (['HaoExec'] if hao else (*BOOT_PROVIDERS,*extra)):
        hits=[k for k,v in index.items() if any((p.parents[1] if p.parent.name=='Contents' else p.parent).name==name+'.kext' for p,i in v)]
        for key in hits:visit(key)
        if not hits:graph[name]=dict(state='missing')
    return graph
if __name__=='__main__':
    home=Path.home()
    result={tag:scan(home/path/'System/Library/Extensions') for tag,path in [('25G342','w/kdk-x86-kexts-25G342'),('26B131','macos27/root/new')]}
    result['Hao']=scan(home/'macos27/runtime/payload',True)
    print(json.dumps(result,indent=2))

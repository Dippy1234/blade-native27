"""Check provider metadata and version requests without loading any extensions."""
import json,plistlib,subprocess as sp
from pathlib import Path
from drivers import scan
from inspect_macho import require

def versions(values):
    # Build just Apple's parser for the host, with its signed 64-bit version type.
    text=Path('src/xnu/libkern/OSKextVersion.c').read_text()
    code=text[:text.index('#ifdef KERNEL')]+'''#include <stdio.h>
#include <stdint.h>
#define OS_FALLTHROUGH __attribute__((fallthrough))
typedef int64_t OSKextVersion;
'''+text[text.index('#define VERS_MAJOR_DIGITS'):text.index('\nBoolean\nOSKextVersionGetString')]+'''
int main(int argc,char **argv){
 for(int i=1;i<argc;i++)printf("%lld\\n",(long long)OSKextParseVersionString(argv[i]));
}
'''
    exe=Path('build/handoff/versions')
    exe.parent.mkdir(exist_ok=True)
    sp.run(['clang','-std=c11','-Werror','-x','c','-','-o',exe],input=code,text=True,check=True)
    ordered=sorted(values)
    parsed=list(map(int,sp.check_output([exe,*ordered],text=True).splitlines()))
    require(len(ordered)==len(parsed))
    return dict(zip(ordered,parsed))

def bundle_info(root,graph):
    info={}
    for name,item in graph.items():
        if 'path' in item:
            info[name]=plistlib.loads((root/item['path']).read_bytes())
    data=plistlib.loads(Path('build/iig-research/symbolsets/symbolsets.plist').read_bytes())
    for kpi in data['SymbolsSets']:info[kpi['CFBundleIdentifier']]=kpi
    return info

def dependencies(graph,info):
    edges=[]
    for owner,item in graph.items():
        for key,wanted in item.get('dependencies',{}).items():
            provider=info.get(key,{})
            edges.append((owner,key,wanted,provider.get('OSBundleCompatibleVersion',''),
                          provider.get('CFBundleVersion','')))
    numbers=versions({v for row in edges for v in row[2:]})
    failures=[]
    below=[]
    for row in edges:
        request,minimum,current=map(numbers.get,row[2:])
        if min(request,minimum,current)<0 or minimum>current or request>current:failures.append(row)
        elif request<minimum:below.append(row)
    return dict(count=len(edges),invalid=failures,below_compatible=below)

def matches(info,device):
    def entries(name):
        return info[name].get('IOKitPersonalities',{}).values()
    def has(bundle,provider,cls,**attrs):
        return any(p.get('IOProviderClass')==provider and p.get('IOClass')==cls and
                   all(k in p and p[k]==v for k,v in attrs.items()) for p in entries(bundle))
    mass='com.apple.iokit.IOUSBMassStorageDriver'
    return dict(
        acpi=has('com.apple.driver.AppleACPIPlatform','IOPlatformExpertDevice','AppleACPIPlatformExpert',IONameMatch='ACPI'),
        xhci=has('com.apple.driver.usb.AppleUSBXHCIPCI','IOPCIDevice','AppleUSBXHCIPCI',
                 IOPCIClassMatch=f"0x{device['class']<<8:08x}"),
        usb=has('com.apple.driver.usb.AppleUSBHostCompositeDevice','IOUSBHostDevice','AppleUSBHostCompositeDevice',
                bDeviceClass=device['bDeviceClass'],bDeviceSubClass=device['bDeviceSubClass']),
        interface=has(mass,'IOUSBHostInterface','IOUSBMassStorageInterfaceNub',
                      bInterfaceClass=device['bInterfaceClass'],bInterfaceSubClass=device['bInterfaceSubClass']),
        nub=has(mass,'IOUSBMassStorageInterfaceNub','IOUSBMassStorageDriverNub'),
        transport=has(mass,'IOUSBMassStorageDriverNub','IOUSBMassStorageDriver',bInterfaceProtocol=device['bInterfaceProtocol']),
        scsi=has('com.apple.iokit.IOSCSIBlockCommandsDevice','IOSCSIPeripheralDeviceNub','IOSCSIPeripheralDeviceType00',
                 **{'Peripheral Device Type':device['type']}),
        block=has('com.apple.iokit.IOStorageFamily','IOBlockStorageDevice','IOBlockStorageDriver'),
        gpt=has('com.apple.iokit.IOStorageFamily','IOMedia','IOGUIDPartitionScheme',IOPropertyMatch={'Whole':True}),
        apfs=has('com.apple.filesystems.apfs','IOMedia','AppleAPFSContainerScheme',
                 IOPropertyMatch=[{'Content Hint':'7C3457EF-0000-11AA-AA11-00306543ECAC'}]),
        uuid=has('com.apple.driver.AppleFileSystemDriver','IOResources','AppleFileSystemDriver',IOResourceMatch='boot-uuid'))

def observed():
    pci=Path('/sys/bus/pci/devices/0000:00:0d.0').resolve(strict=True)
    usb=(pci/'usb2/2-3').resolve(strict=True)
    interface=(usb/'2-3:1.0').resolve(strict=True)
    disks=[p for p in Path('/sys/class/block').glob('sd*') if not (p/'partition').exists() and p.resolve().is_relative_to(interface)]
    require(len(disks)==1 and (disks[0]/'device/model').read_text().strip()=='400_MTFDKBK5')
    fields={}
    for base,keys in [(pci,['vendor','device','class']),(usb,['idVendor','idProduct','bDeviceClass','bDeviceSubClass']),
                      (interface,['bInterfaceClass','bInterfaceSubClass','bInterfaceProtocol']),(disks[0]/'device',['type'])]:
        for key in keys:fields[key]=int((base/key).read_text().strip(),16 if key!='type' else 10)
    require((fields['vendor'],fields['device'],fields['idVendor'],fields['idProduct'])==(0x8086,0x9a17,0x152d,0xf583))
    return fields

def report(device):
    root=Path.home()/'w/kdk-x86-kexts-25G342/System/Library/Extensions'
    graph=scan(root)
    info=bundle_info(root,graph)
    return dict(device=device,criteria=matches(info,device),versions=dependencies(graph,info),
                loaded=False,mounted=False)

if __name__=='__main__':
    result=report(observed())
    Path('build/boot-providers.json').write_text(json.dumps(result,indent=2))
    print(result)

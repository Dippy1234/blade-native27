"""Offline, zero-slide link experiment. Never consumed by EFI."""
import hashlib, json, os, plistlib, re, struct, subprocess, sys, tempfile
from pathlib import Path
from drivers import scan
from verify_collection import commands,segment,verify
from inspect_macho import inspect, require
import thunder_kext

SOURCE=Path.home()/'w/xnulinux-publish/x86/kcgen/kcgen.py'
DIGEST='e24ae9369154f0b89e104e1327031a8a8ad3db93ff843fae400c4ce74f7a75e7'
ROOT=Path.home()/'w/kdk-x86-kexts-25G342/System/Library/Extensions'
KERNEL=Path('build/iig-research/kernel.layout-probe')
OUT=Path('build/collection-research')

# The 25G342 Sandbox kext's two functions that macOS 27 needs translated. See rootprobe/darwin27/darwin27.c.
DARWIN27=('com.apple.security.sandbox:_profile_init=_x27_profile_init,_x27_profile_init_original',
          'com.apple.security.sandbox:_hook_policy_syscall=_x27_policy_syscall,_x27_policy_syscall_original')

# The Surface's 25G342 AppleDiskImages2: macOS 27.3.1's programs speak a newer version. See rootprobe/darwin27/disk_images.inc.
DISK_IMAGES=tuple('com.apple.driver.AppleDiskImages2:__ZN'+f'{function}=_x27_di_{name},_x27_di_{name}_original' for function,name in (
    ('25DIDeviceCreatorUserClient12CreateDeviceEP8OSObjectPvP25IOExternalMethodArguments','create'),
    ('20DIDeviceIOUserClient7ConnectEP8OSObjectPvP25IOExternalMethodArguments','connect'),
    ('20DIDeviceIOUserClient14externalMethodEjP25IOExternalMethodArgumentsP24IOExternalMethodDispatchP8OSObjectPv','method'),
    ('20DIDeviceIOUserClient24registerNotificationPortEP8ipc_portjj','port')))

# The model's name, when the boot-arg blade-model asks for another. See rootprobe/darwin27/model.inc.
MODEL=('com.apple.driver.AppleACPIPlatform:__ZN23AppleACPIPlatformExpert12getModelNameEPci=_x27_model,_x27_model_original',)

# Linked against by others but never started: they drive the firmware's runtime services and its variables.
DORMANT=('com.apple.driver.AppleEFIRuntime','com.apple.driver.AppleEFINVRAM')

# Seeing an embedded controller, these take the computer for a Mac and wait for an Apple SMC, or for each other, without
# a time limit, on the thread that starts everything on IOResources (photo entry7-20261220.jpg). The Blade has one. They
# look for a name that does not exist instead, and act as in the VM, which has none. AppleACPIPlatform keeps the real name.
NO_EC=('com.apple.driver.AppleBusPowerController','com.apple.iokit.IOUSBHostFamily')

def hide_ec(data,header):
    """Rename PNP0C09 in the text segments of the NO_EC drivers; returns the changed collection."""
    result=bytearray(data)
    for tag,c in commands(data,header,12):
        if tag!=0x80000035 or c[32:].rstrip(b'\0').decode() not in NO_EC:continue
        hits=[]
        for tag2,c2 in commands(data,struct.unpack_from('<Q',c,16)[0],11):
            if tag2!=25:continue
            _,a,b=segment(c2,len(data))
            at=data.find(b'\0PNP0C09\0',a,b)
            if at>=0:
                require(data.find(b'\0PNP0C09\0',at+1,b)<0)
                hits.append(at)
        require(len(hits)==1)
        result[hits[0]:hits[0]+9]=b'\0NO-EC09\0'
    require(sum(a!=b for a,b in zip(result,data))==len(NO_EC)*len([1 for a,b in zip(b'PNP0C09',b'NO-EC09') if a!=b]))
    return bytes(result)

# The Micron's JMicron bridge drops out under UAS: 17 USB resets in one boot (photo uas-errors-20261220.jpg). The owner's
# Arch turns UAS off for it too. Same form as Apple's own rules in USBStorageDeviceSpecifics.kext.
PLAIN_USB={'BladeMicron_5421_62851':{
    'CFBundleIdentifier':'com.apple.iokit.IOUSBMassStorageDriver','IOClass':'IOUSBMassStorageInterfaceNub',
    'IOProviderClass':'IOUSBHostInterface','Physical Interconnect':'USB','Physical Interconnect Location':'External',
    'USB Mass Storage Characteristics':{'Force BOT Protocol':'true'},
    'bConfigurationValue':1,'bInterfaceNumber':0,'idProduct':0xf583,'idVendor':0x152d}}

# Programs ask IOUSBHostFamily for a buffer (request 10 of its framework clients) with the size alone up to macOS 26; the IOUSBHost library
# of 27.3.1 adds a second number, options. The family is 26.7's, the last one for Intel, and refuses two numbers with "bad argument", so
# no camera picture ever arrived. It reads only the first, and every other request of that library has the counts it expects (compared
# one by one, 2026-12-22). The counts of the first twelve requests, the same in the device's and the interface's list, find the place.
USB_COUNTS=((1,0,0,0),(1,0,0,0),(7,0,1,0),(1,0,0,0),(5,0,1,0xffffffff),(0,0,1,0),(0,0,1,0),(0,0,2,0),(0,0,2,0),(0,0,2,0),(1,0,1,0),(1,0,0,0))
USB_BUFFER=10

def usb_buffer(data,header):
    """Let request 10 of both IOUSBHost framework clients take two numbers; returns the changed collection."""
    pattern=re.compile(b''.join(b'.{8}'+re.escape(struct.pack('<4I',*row)) for row in USB_COUNTS),re.S)
    result=bytearray(data);hits=[]
    for tag,c in commands(data,header,12):
        if tag!=0x80000035 or c[32:].rstrip(b'\0')!=b'com.apple.iokit.IOUSBHostFamily':continue
        for tag2,c2 in commands(data,struct.unpack_from('<Q',c,16)[0],11):
            if tag2!=25:continue
            _,a,b=segment(c2,len(data))
            hits+=[m.start() for m in pattern.finditer(data,a,b)]
    require(len(set(hits))==2)
    for at in set(hits):struct.pack_into('<I',result,at+24*USB_BUFFER+8,2)
    return bytes(result)

def macos_build():
    about=os.environ.get('BLADE_OS_PLIST')
    return plistlib.loads(Path(about).read_bytes())['ProductBuildVersion'] if about else ''

# AppleACPIPlatformExpert::evaluateObject: cmpl $4, %eax; ja: a name of more than 4 letters is a "bad argument" (25G342, read 2026-12-24). Behind it is ACPICA's
# AcpiEvaluateObject, which takes whole paths. Power resources get no device of their own, so their _ON and _OFF can only be reached by path (nv_rtd3.cpp).
NAME_LIMIT=bytes.fromhex('ff903001000083f80477c4f605')
def acpi_paths(data):
    """Let evaluateObject take a path of up to 96 letters."""
    require(data.count(NAME_LIMIT)==1)
    return data.replace(NAME_LIMIT,NAME_LIMIT.replace(b'\xf8\x04',b'\xf8\x60'))

def windows_2015(data,header):
    """Let AppleACPIPlatform also answer yes to _OSI("Windows 2015"), as the owner's SSDT-XOSI and Arch do.

    The firmware describes the trackpad for that system. The answer takes the place of "3.0 _SCP Extensions", an entry
    that is switched off and that nothing else points at.
    """
    result=bytearray(data)
    position,=[struct.unpack_from('<Q',c,16)[0] for tag,c in commands(data,header,12)
               if tag==0x80000035 and c[32:].rstrip(b'\0')==b'com.apple.driver.AppleACPIPlatform']
    spans=[segment(c,len(data)) for tag,c in commands(data,position,11) if tag==25]
    old,new=b'\x003.0 _SCP Extensions\0',b'\0Windows 2015\0'
    texts=[at for name,a,b in spans if name=='__TEXT' for at in [data.find(old,a,b)] if at>=0]
    require(len(texts)==1 and data.count(old)==1)
    pointer=struct.pack('<Q',0xffffff8000100000+texts[0]+1)
    entries=[at for name,a,b in spans if name!='__LINKEDIT' for at in [data.find(pointer,a,b)] if at>=0]
    require(len(entries)==1 and data.count(pointer)==1)
    require(data[entries[0]+16]==0xd)       # optional, and off
    result[texts[0]:texts[0]+len(new)]=new
    result[entries[0]+16:entries[0]+18]=b'\0\x02'   # on, with the same level as Darwin's entry
    return bytes(result)

# IO80211Family 25G342 answers EINVAL unless a scan result or the current network is asked for with 0x8e0 bytes. macOS 27
# asks with 0x8e8: the same fields, then 8 new bytes at the end, which the program zeroes first. So every scan failed.
WIFI_RESULT=((b'__ZL14getSCAN_RESULTP17',0xf70d4),(b'__ZL18getCURRENT_NETWORKP17',0xf8b99))
def wifi_results(data,header):
    """Let macOS 27's longer Wi-Fi scan results through. The family still fills the first 0x8e0 bytes only."""
    result=bytearray(data)
    found=[struct.unpack_from('<Q',c,16)[0] for tag,c in commands(data,header,12)
           if tag==0x80000035 and c[32:].rstrip(b'\0')==b'com.apple.iokit.IO80211Family']
    if not found:return data
    position,=found
    spans=[segment(c,len(data)) for tag,c in commands(data,position,11) if tag==25]
    (a,b),=[(a,b) for name,a,b in spans if name in ('__TEXT_EXEC','__TEXT') and data.find(WIFI_OLD,a,b)>=0]
    at=[];i=data.find(WIFI_OLD,a,b)
    while i>=0:at.append(i);i=data.find(WIFI_OLD,i+1,b)
    require(len(at)==2 and at[1]-at[0]==WIFI_RESULT[1][1]-WIFI_RESULT[0][1])
    for i in at:result[i:i+len(WIFI_NEW)]=WIFI_NEW
    return bytes(result)
# cmpl $0x8e0, 0x18(%rcx); movl $0x16, %eax
WIFI_OLD=bytes.fromhex('817918e0080000b816000000')
WIFI_NEW=bytes.fromhex('817918e8080000b816000000')

def wifi_join(data,header,target):
    """setASSOCIATE's one call to IO80211Glue::sendIOUCToWcl goes to rootprobe/darwin27/wifi_join.inc."""
    found=[struct.unpack_from('<Q',c,16)[0] for tag,c in commands(data,header,12)
           if tag==0x80000035 and c[32:].rstrip(b'\0')==b'com.apple.iokit.IO80211Family']
    position,=found
    places=[]
    for tag,c in commands(data,position,11):
        if tag!=25:continue
        va,_,start,length=struct.unpack_from('<4Q',c,24)
        i=data.find(JOIN_CALL,start,start+length)
        while i>=0 and b'TEXT' in c[8:24]:
            places.append((i+len(JOIN_CALL)-5,va+i+len(JOIN_CALL)-start));i=data.find(JOIN_CALL,i+1,start+length)
    (at,after),=set(places)
    distance=target-after
    require(-2**31<=distance<2**31)
    result=bytearray(data)
    result[at:at+5]=b'\xe8'+struct.pack('<i',distance)
    return bytes(result)
# movl $0x38c,%r8d; movl $0x802869c8,%esi; movl $0x14,%edx; movq %rbx,%rcx; movq %r12,%r9; callq sendIOUCToWcl
JOIN_CALL=bytes.fromhex('41b88c030000'+'bec8692880'+'ba14000000'+'4889d9'+'4d89e1'+'e8')+struct.pack('<i',-0xf36c6)

def symbol(kernel,name):
    rows=[l.split() for l in subprocess.check_output(['llvm-nm',str(kernel)],text=True).splitlines()]
    value,=[int(r[0],16) for r in rows if len(r)==3 and r[2]==name]
    return value

# WindowServer's wait for every graphics chip at the start: rootprobe/gpu_wait.inc leaves out an NVIDIA chip that is off.
GPU_WAIT={'_IORecursiveLockSleepDeadline':'_blade_wrangler_wait'}

# Disks through FSKit: lifs' questions go through rootprobe/darwin27/lifs.inc, which makes them as long as 27.3.1 wants them.
LIFS_SEND={'_mach_msg_send_from_kernel_proper':'_blade_lifs_send'}
# The answers lifs takes, by number: their sizes in 25G342. 27.3.1's lifs (read in Apple's own kernel) has three of these longer: new fields at the
# end of "attributes set" and "mounted" (more of the volume), and another layout for a clone, which lifs then refuses itself, by the kind of request.
LIFS_ANSWERS=(0x28,0x28,0x10,0x58,0x1d0,0x1d0,0x278,0x300,0xd8,0x28,0x1d0,0x190,0x410,0xd8,0xd8,0xc8,0x30,0x80,0x18,0x78,0x18,0x30,0x180,0x28,0x28,0x108,0x1d0)
LIFS_LONGER={14:0xe0,25:0x118,26:0x208}

def lifs_answers(data,header):
    """Let 27.3.1's three longer answers into lifs. It copies no more than it asked for (lifs_request_done); returns the changed collection."""
    pattern=re.compile(b''.join(b'.{8}'+re.escape(struct.pack('<4I',0,n,0,0 if i else 0x18)) for i,n in enumerate(LIFS_ANSWERS)),re.S)
    result=bytearray(data);hits=set()
    for tag,c in commands(data,header,12):
        if tag!=0x80000035 or c[32:].rstrip(b'\0')!=b'com.apple.filesystems.lifs':continue
        for tag2,c2 in commands(data,struct.unpack_from('<Q',c,16)[0],11):
            if tag2!=25:continue
            _,a,b=segment(c2,len(data))
            hits|={m.start() for m in pattern.finditer(data,a,b)}
    require(len(hits)==1)
    at,=hits
    for n,size in LIFS_LONGER.items():struct.pack_into('<I',result,at+24*n+12,size)
    return bytes(result)

# The family's messages, to rootprobe/darwin27/wifi_log.inc. CCLogStream::log prints keys and packets: nowhere.
WIFI_LOG={'_IOLog':'_blade_say','__ZN11CCLogStream9shouldLogE16CCStreamLogLevel':'_blade_cc_should',
          '__ZN11CCLogStream3logE16CCStreamLogLevelPKcz':'_blade_cc_nothing',
          **{f'__ZN11CCLogStream{n}EPKcz':'_blade_cc_log' for n in ('12logEmergency','8logAlert','7logCrit','7logWarn','9logNotice','7logInfo')},
          **{f'__ZN11CCLogStream{n}EyPKcz':'_blade_cc_log_if' for n in ('14logEmergencyIf','10logAlertIf','11logNoticeIf','9logInfoIf')}}

# SurfaceTHC's one-finger touch pointer ("Surface Touch Pointer", Usage 1:2) has no driver in normal boot because
# Apple's generic pointing personality lives in IOHIDEventDriverSafeBoot (OSBundleRequired = Safe Boot).
SURFACE_POINTER={'SurfaceTouchPointer':{
    'CFBundleIdentifier':'com.apple.iokit.IOHIDFamily','IOClass':'IOHIDEventDriver',
    'IOProviderClass':'IOHIDInterface','Product':'Surface Touch Pointer',
    'DeviceUsagePairs':[{'DeviceUsagePage':1,'DeviceUsage':2}],
    'HIDDefaultBehavior':''}}

def dormant(text):
    old="    exe = info.get('CFBundleExecutable')\n    relpath = None\n"
    require(text.count(old)==1)
    return text.replace(old,f"    if info['CFBundleIdentifier'] in {DORMANT!r}:\n        info.pop('IOKitPersonalities',None)\n"
        f"    if info['CFBundleIdentifier'] == 'com.apple.iokit.IOUSBMassStorageDriver':\n"
        f"        info['IOKitPersonalities'].update({PLAIN_USB!r})\n"
        f"    if info['CFBundleIdentifier'] == 'com.apple.iokit.IOHIDEventDriver':\n"
        f"        info['IOKitPersonalities'].update({SURFACE_POINTER!r})\n"
        f"    if info['CFBundleIdentifier'] == {thunder_kext.LOGS[0]!r}:\n"
        f"        info['IOKitPersonalities'] = {thunder_kext.RULE!r}\n"+old)

def adapt(detours=False):
    # GPL-2.0-only. Build a private experimental derivative of the reviewed revision.
    raw=SOURCE.read_bytes()
    require(hashlib.sha256(raw).hexdigest()==DIGEST)
    lines=raw.decode().splitlines(True)
    def section(first,last):
        return ''.join(lines[first-1:last])
    def wireless_log(text):
        # The laptop has no serial line, so kprintf shows nothing: these two drivers' messages go to our own boot log.
        old='            target = exports.get(name)\n'
        require(text.count(old)==1)
        return text.replace(old,f"            if im.ident in {('com.zxystd.AirportItlwm','com.zxystd.IntelBluetoothFirmware',*thunder_kext.LOGS)!r} and name in ('_kprintf','_printf','_IOLog'):\n"
                                "                name = '_blade_say'\n"
                                f"            if im.ident == 'com.apple.iokit.IO80211Family': name = {WIFI_LOG!r}.get(name, name)\n"
                                f"            if im.ident == 'com.apple.AppleGPUWrangler': name = {GPU_WAIT if macos_build()=='26C91' else {}!r}.get(name, name)\n"
                                f"            if im.ident == 'com.apple.filesystems.lifs': name = {LIFS_SEND if macos_build()=='26C91' else {}!r}.get(name, name)\n"+old)
    def in_kext_parents(text):
        # A class whose parent is in the same kext points at it with a local relocation, which the reviewed code does
        # not follow (VoodooI2CHID has three). The linked image holds the parent's address either way.
        for old,new in (("    done, patched = set(), {}\n",
                         "    metaclass = {v: n[len('__ZN'):-len('10gMetaClassE')] for n, v in values.items() if n.endswith('10gMetaClassE')}\n"
                         "    done, patched = set(), {}\n"),
                        ("        parent = parent_of.get(values.get(f'__ZN{cls}10superClassE'))\n",
                         "        pointer = values.get(f'__ZN{cls}10superClassE')\n"
                         "        parent = parent_of.get(pointer)\n"
                         "        if parent is None and pointer and pointer >= kernel_end:\n"
                         "            parent = metaclass.get(struct.unpack_from('<Q', img, pointer - base)[0])\n")):
            require(text.count(old)==1)
            text=text.replace(old,new)
        return text
    return (section(1,2)+'''# Modified for Blade native research, 16 December 2026.
# Zero-slide only. No Linux service, detours, host symbol or appended trailer.
import json, hashlib
'''+section(20,30)+section(32,151 if detours else 148).replace('for x86/xnu86','offline probe')+
            section(152,177)+'''        relative = os.path.relpath(b,os.path.dirname(a.system_kext))
        if relative.startswith('../'):
            # The owner's trackpad drivers, outside Apple's folder. The whole list is checked in build().
            at = b.split(os.sep)
            first = next((i for i, part in enumerate(at) if part.endswith('.kext')), None)
            if first is None:
                die('bundle outside Extensions')
            relative = '/'.join(at[first:])
        bundle_path = '/System/Library/Extensions/' + relative
'''+section(181,238)+'''    # A rule that names a driver which is not here makes its device wait for that driver for ever, and macOS with it.
    present = {info['CFBundleIdentifier'] for info in kext_dicts}
    for info in kext_dicts:
        rules = info.get('IOKitPersonalities', {})
        for name in [n for n, r in rules.items()
                     if not {r[k] for k in ('CFBundleIdentifier', 'CFBundleIdentifierKernel') if k in r} <= present]:
            del rules[name]
    seed = hashlib.sha256(kdata)
    for im in images[1:]:
        seed.update(im.m.data)
    seed.update(plistlib.dumps(kext_dicts, fmt=plistlib.FMT_BINARY))
    kc_uuid = uuid.UUID(bytes=seed.digest()[:16], version=5).bytes
'''+wireless_log(in_kext_parents(section(240,387 if detours else 385)))+section(388,433)+'''    if '_xnulinux_host' in exports:
        die('hosted kernel')
    with open(a.out, 'xb') as f:
        f.write(img)
    with open(a.out+'.json','x') as f:
        json.dump(dict(base=base, header=hdr_va-base, size=size, slide=0,
                       relocations=len(rebases),uuid=kc_uuid.hex()),f)
'''+section(445,523 if detours else 486)+''.join(lines[524:]))

# IOHIDFamily tells the screen's power about input itself only while no IOHIDEventService client listens: then hidd is expected to do it, and
# macOS 27's (made for Apple's chips) does not. So the screen's idle clock ran from the start, whatever was typed, and nothing would wake it.
# ShouldPostDisplayActivityTickles (keyboards and pointers only, PrimaryUsagePage 1): a found client no longer changes the answer.
TICKLES=(bytes.fromhex('4c89e74c89fe'),bytes.fromhex('4885c074dc4531f6'),bytes.fromhex('4885c074dc909090'))

def input_wakes(data,header):
    """Keyboards and pointers always count as somebody being there; returns the changed collection."""
    call,old,new=TICKLES
    result=bytearray(data);hits=[]
    for tag,c in commands(data,header,12):
        if tag!=0x80000035 or c[32:].rstrip(b'\0')!=b'com.apple.iokit.IOHIDFamily':continue
        for tag2,c2 in commands(data,struct.unpack_from('<Q',c,16)[0],11):
            if tag2!=25:continue
            _,a,b=segment(c2,len(data))
            hits+=[m.start()+11 for m in re.compile(re.escape(call)+b'\xe8.{4}'+re.escape(old),re.S).finditer(data,a,b)]
    require(len(set(hits))==1)
    at=hits[0];require(data[at:at+8]==old)
    result[at:at+8]=new
    return bytes(result)

def build(kernel=KERNEL,out=OUT,detours=(),extra=(),own=(),wifi27=True):
    out.mkdir(exist_ok=True)
    graph=scan(ROOT,extra=extra)
    bundles=[]
    for name,row in sorted(graph.items()):
        if row['state']=='kernel interface required':continue
        require(row['state'] in ('Intel slice','plist only'))
        plist=ROOT/row['path']
        bundles.append(plist.parents[1] if plist.parent.name=='Contents' else plist.parent)
    for bundle,key,row in own:
        require(key not in graph and row['state']=='Intel slice')
        graph[key]=row
        bundles.append(bundle.resolve())
    info=inspect(str(kernel))
    require(info['sha256']==json.loads(kernel.with_name('kernel.json').read_text())['sha256'])
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        script=Path(tmp)/'kcgen.py'
        script.write_text(dormant(adapt(True)) if detours else adapt())
        image=Path(tmp)/'zero-slide.bin'
        subprocess.run([sys.executable,'-I',script,'-k',kernel,'-s',ROOT/'System.kext','-o',image,*(f'--detour={d}' for d in detours),*bundles],check=True)
        meta=json.loads(Path(str(image)+'.json').read_text())
        if extra:
            data=acpi_paths(windows_2015(hide_ec(image.read_bytes(),meta['header']),meta['header']))
            if wifi27:      # macOS 27's airportd only; Apple's 26 Recovery speaks the family's own layout
                data=wifi_join(wifi_results(data,meta['header']),meta['header'],symbol(kernel,'_blade_join_send'))
            if macos_build()=='26C91':data=lifs_answers(input_wakes(usb_buffer(data,meta['header']),meta['header']),meta['header'])
            image.write_bytes(data)
        meta.update(verify(image.read_bytes(),meta,graph,info["rip"]))
        meta.update(kernel=info['sha256'],sha256=hashlib.sha256(image.read_bytes()).hexdigest(),transfer=False)
        image.replace(out/image.name)
        (out/'layout.json').write_text(json.dumps(meta,indent=2))
        print(meta)
        return meta


def checked_layout():
    meta=json.loads((OUT/'layout.json').read_text())
    data=(OUT/'zero-slide.bin').read_bytes()
    info=inspect(str(KERNEL))
    require(hashlib.sha256(data).hexdigest()==meta['sha256'] and meta['kernel']==info['sha256'])
    result=verify(data,meta,scan(ROOT),info['rip'])
    require(all(meta[k]==v for k,v in result.items()))
    return meta

if __name__=='__main__':build()

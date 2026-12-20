"""The owner's own VoodooI2C trackpad drivers, copied from the OCUSB stick: pinned, and described for the collection."""
import hashlib,plistlib
from pathlib import Path
from inspect_macho import inspect,require

FOLDER=Path('private/opencore-trackpad/Kexts')
# VoodooGPIO is only there because VoodooI2C links against it; with -vi2c-force-polling nothing uses it.
KEXTS={
    'VoodooI2C.kext/Contents/PlugIns/VoodooI2CServices.kext':'59df67b0',
    'VoodooI2C.kext/Contents/PlugIns/VoodooGPIO.kext':'5ecd3395',
    'VoodooI2C.kext/Contents/PlugIns/VoodooInput.kext':'6f7ec202',
    'VoodooI2C.kext':'3ec2c36d',
    'VoodooI2CHID.kext':'46a3099b'}

def bundles():
    rows=[]
    for name,digest in KEXTS.items():
        bundle=FOLDER/name
        info=plistlib.loads((bundle/'Contents/Info.plist').read_bytes())
        program=bundle/'Contents/MacOS'/info['CFBundleExecutable']
        require(not program.is_symlink() and hashlib.sha256(program.read_bytes()).hexdigest().startswith(digest))
        data=inspect(str(program))
        require(any(s.get('arch')=='x86_64' and s.get('filetype')==11 for s in data.get('slices',[data])))
        rows.append((bundle,info['CFBundleIdentifier'],dict(path=name+'/Contents/Info.plist',state='Intel slice',
            dependencies=info['OSBundleLibraries'],version=info['CFBundleVersion'],sha256=data['sha256'])))
    return rows

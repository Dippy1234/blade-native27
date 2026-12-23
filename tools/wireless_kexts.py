"""The owner's Wi-Fi and Bluetooth firmware drivers for the Intel BE200, copied from the OCUSB stick: pinned, and described for the collection."""
import hashlib,os,plistlib
from pathlib import Path
from inspect_macho import inspect,require

FOLDER=Path('private/opencore-wireless/Kexts')
# Wi-Fi: Fix31 Debug (2.4.0_FIX31_20261109) of github.com/Ersiter/Eric-AirportItlwm, downloaded with the owner's OK on 20 December;
# zip sha256 bd842623...4b266f9 as GitHub lists it. The stick's copy (06f86dbf) stays in FOLDER, to go back to.
# Lilu, BlueToolFixup and IntelBTPatcher stay out: they rewrite the running kernel.
KEXTS={'AirportItlwm-Tahoe-BE200.kext':(Path('private/eric-airportitlwm/x'),'04d64499e8d84a2316935b1c70c20cd088d0853cf428c343e6a4e5bdad67df46'),
       'IntelBluetoothFirmware.kext':(FOLDER,'397376f7')}
# BLADE_WIFI=awdl: the same driver's source of 21 December, compiled here (tools/airportitlwm_build.py). It has AirDrop's direct link behind the
# boot argument -itlawdl. No digest: it must pass the author's vtable check against our IO80211Family, which the build script runs.
if os.environ.get('BLADE_WIFI')=='awdl':
    KEXTS['AirportItlwm.kext']=(Path('build/airportitlwm'),'');del KEXTS['AirportItlwm-Tahoe-BE200.kext']

def bundles():
    rows=[]
    for name,(folder,digest) in KEXTS.items():
        bundle=folder/name
        info=plistlib.loads((bundle/'Contents/Info.plist').read_bytes())
        program=bundle/'Contents/MacOS'/info['CFBundleExecutable']
        require(not program.is_symlink() and hashlib.sha256(program.read_bytes()).hexdigest().startswith(digest))
        data=inspect(str(program))
        require(any(s.get('arch')=='x86_64' and s.get('filetype')==11 for s in data.get('slices',[data])))
        rows.append((bundle,info['CFBundleIdentifier'],dict(path=name+'/Contents/Info.plist',state='Intel slice',
            dependencies=info['OSBundleLibraries'],version=info['CFBundleVersion'],sha256=data['sha256'])))
    return rows

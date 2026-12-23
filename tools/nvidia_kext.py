"""The NVIDIA driver (nullmoth's NVRM, GPL-3.0, with NVIDIA's open kernel modules, MIT) for the kernel's collection, only when asked for: BLADE_NVIDIA=1.
Built before by: nvidia_core.py core, modeset, driver. It does nothing while the chip is switched off in the firmware. tools/trial_stage.py adds
-nvrmnogo: the driver places the chip's memory window and stops there. Never published as a finished file together with Apple's."""
import plistlib,shutil
from pathlib import Path
from inspect_macho import inspect,require
MADE=Path('build/nvidia/nvrm/NVRM.kext');IDENT='com.nullmoth.NVRM'

def kext(folder):
    """Returns its row for collection_probe.build(own=...)."""
    bundle=Path(folder)/'NVRM.kext';shutil.copytree(MADE,bundle)
    about=plistlib.loads((bundle/'Contents/Info.plist').read_bytes())
    require(about['CFBundleIdentifier']==IDENT)
    about['OSBundleRequired']='Root'
    (bundle/'Contents/Info.plist').write_bytes(plistlib.dumps(about))
    data=inspect(str(bundle/'Contents/MacOS/NVRM'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,IDENT,dict(path='NVRM.kext/Contents/Info.plist',state='Intel slice',dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

"""Read-only inspection of the supplied 26B131 restore archive."""
from pathlib import Path
import json,zipfile,plistlib
from inspect_macho import require
base=Path.home()/'macos27'
archive=base/'dl/UniversalMac_27.2.1_26B131_Restore.ipsw'
with zipfile.ZipFile(archive) as z:
    entry=z.getinfo('BuildManifest.plist')
    require(entry.file_size<128<<20)
    manifest=plistlib.loads(z.read(entry))
    require(manifest['ProductBuildVersion']=='26B131')
    identities=manifest['BuildIdentities']
    paths=sorted({i['Manifest']['KernelCache']['Info']['Path'] for i in identities})
    require(all(p in z.namelist() for p in paths))
    summary=dict(build=manifest['ProductBuildVersion'],identities=len(identities),cache_paths=paths,
        archive_boot_files=[p for p in z.namelist() if p.lower().endswith(('.efi','.kc','createinstallmedia','installassistant.pkg'))],
        standalone_files={p:(base/'root/new'/p).is_file() for p in ['System/Library/CoreServices/boot.efi','System/Library/KernelCollections/BootKernelExtensions.kc','System/Library/Kernels/kernel']})
    Path('private/restore-inventory.json').write_text(json.dumps(summary,indent=2))
    print(len(paths),'cache paths',len(summary['archive_boot_files']),'archive boot files',summary['standalone_files'])

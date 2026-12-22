"""The main-drive install files with the OLED MacBook Pro's model name: build/surface-oled-26B131. The kernel is that of
build/surface-ready-26B131, the loader adds blade-model (see tools/menu_stage.py). Writes only in build/."""
import hashlib,json,shutil
from pathlib import Path
import surface_write as W
from surface_write import require
ready,out=Path('build/surface-ready-26B131'),Path('build/surface-oled-26B131')
told=json.loads((ready/'build.json').read_text());args=told['args']+' blade-model=Mac17,11'
if out.exists():shutil.rmtree(out)
out.mkdir();W.OUT=Path('build/stage-oled');W.OUT.mkdir(exist_ok=True)
mac,flat,*_=W.loader('internal',Path('build')/told['kernel_build'],args)
require(flat==(ready/'FLAT.BIN').read_bytes()==Path('build/usb-menu/TEST.BIN').read_bytes(),'not the kernel that is tested from the stick')
(out/'MAC.EFI').write_bytes(mac);(out/'FLAT.BIN').write_bytes(flat)
lines=(ready/'install-to-efi.sh').read_text().split('\n')
for key,value in (('READY=',out.resolve()),('EFI_SHA=',hashlib.sha256(mac).hexdigest()),('FLAT_SHA=',hashlib.sha256(flat).hexdigest())):
    at,=[i for i,l in enumerate(lines) if l.startswith(key)];lines[at]=f'{key}"{value}"'
(out/'install-to-efi.sh').write_text('\n'.join(lines))
(out/'build.json').write_text(json.dumps(dict(told,args=args),indent=2)+'\n')
print('Ready in',out,'from',told['kernel_build'])

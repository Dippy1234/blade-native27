"""The files of the USB stick's start-up menu, in build/usb-menu (tools/usb_menu.sh puts them on the stick):
MAC.EFI + FLAT.BIN   the safe copy of the laptop's 27.2.1 kernel (build/surface-good-26B131), byte for byte
MODEL.EFI            TEST.BIN again, with the model name of the OLED MacBook Pro (blade-model)
TEST.EFI + TEST.BIN  the newest 27.2.1 kernel (build/surface-ready-26B131)     NEW.EFI + NEW.BIN  the 27.3.1 trial (build/trial-26C91)
Each loader opens its own kernel file. Writes only in build/."""
import hashlib,json,os,shutil
from pathlib import Path
import surface_write as W
from surface_write import require

out=Path('build/usb-menu')
if out.exists():shutil.rmtree(out)
out.mkdir()
W.OUT=out/'work';W.OUT.mkdir()
W.PICKER=W.OUT/'picker'
sha=lambda b:hashlib.sha256(b).hexdigest()
good,ready,trial=(Path('build')/n for n in ('surface-good-26B131','surface-ready-26B131','trial-26C91'))
rows={}
# 27.3.1's CoreTypes-0047: Mac17,11 and Mac17,13 are macbookpro-dynamic-island-2026-14, Mac17,10 and Mac17,12 the 16-inch ones
OLED=' blade-model=Mac17,11'
def put(name,data):
    (out/name).write_bytes(data);rows[name]=sha(data)
for name in ('MAC.EFI','FLAT.BIN'):
    data=(good/name).read_bytes()
    require(sha(data) in (good/'install-to-efi.sh').read_text(),'the safe copy is damaged');put(name,data)
told=json.loads((ready/'build.json').read_text());tried=json.loads((trial/'trial.json').read_text())
for short,kernel,args,flat in (('TEST',told['kernel_build'],told['args'],ready/'FLAT.BIN'),('NEW',tried['kernel'],tried['args'],trial/'FLAT.BIN')):
    W.OUT=out/'work'/short;W.OUT.mkdir()
    mac,payload,folder,_,_=W.loader('internal',Path('build')/kernel,args,short+'.BIN')
    require(payload==flat.read_bytes(),f'{short}: not the staged kernel')
    require('FLAT.BIN'.encode('utf-16le') not in mac)
    put(short+'.EFI',mac);put(short+'.BIN',payload)
require(b'<string>26C91</string>' in (out/'NEW.BIN').read_bytes() and b'<string>26B131</string>' in (out/'TEST.BIN').read_bytes())
W.OUT=out/'work/MODEL';W.OUT.mkdir()
mac,payload,*_=W.loader('internal',Path('build')/told['kernel_build'],told['args']+OLED,'TEST.BIN')
require(sha(payload)==rows['TEST.BIN'] and OLED.encode() in mac and OLED.encode() not in (out/'TEST.EFI').read_bytes())
put('MODEL.EFI',mac)
put('BOOTX64.EFI',W.picker())
(out/'SUMS').write_text(''.join(f'{v}  {k}\n' for k,v in rows.items()))
print((out/'SUMS').read_text())

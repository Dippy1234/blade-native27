"""The start-up files of the 27.3.1 trial, in build/trial-26C91: MAC.EFI + FLAT.BIN from the kernel named in build/trial-translator.name.
blade-log: why MenuBarAgent gets no container (its messages go to the start-up log).
The trial's own arguments: the translator from the kernel, its own Cryptexes folder, start-up text, and no "setup is done" mark
(the new system has no account, so Apple's setup must run). Writes only in build/. tools/trial_stick.sh puts them on the USB stick."""
import hashlib,json,shutil
from pathlib import Path
import surface_write as W
from surface_write import require

name=Path('build/trial-translator.name').read_text().strip()
folder=Path('build')/name
new=json.loads(Path('build/new-system/result.json').read_text())
binding=(folder/'binding.h').read_text()
require(name.startswith('surface-mount-') and (folder/'verified.json').exists(),'the trial kernel is not complete')
require(f'"{new["volume"]}"' in binding and '#define BLADE_INTERNAL_ROOT 1' in binding,'the trial kernel is not for the new volume')
W.paired=lambda system:folder
require(W.INTERNAL_ARGS.count(' blade-setup-done=1')==1)
W.INTERNAL_ARGS=' -v'+W.INTERNAL_ARGS.replace(' blade-setup-done=1','')+f' blade-translator=1 blade-cryptexes={new["build"]} blade-log=MenuBarAgent,containermanager,secinitd'
W.INTERNAL_ARGS+=' blade-idle=4 blade-gpu-rest=1'      # rest for the processor and the graphics part: tried by the owner 2026-12-23, about 1.7 W less
W.INTERNAL_ARGS+=' blade-gpu-clock=1350'            # the owner's wish, 2026-12-22; above the chip's own limit the driver would stay at 200 MHz
if (folder/'NVRM.kext').exists():W.INTERNAL_ARGS+=' -nvrmnogo'      # the NVIDIA driver loads and sets up the chip's memory window, no more
# The Wi-Fi driver with AirDrop's direct link, off without this argument (tools/wireless_kexts.py, BLADE_WIFI=awdl)
if (folder/'wifi-awdl').exists():
    require(W.INTERNAL_ARGS.count('xprotectd,rapportd,')==1)
    # rapportd (finds the owner's other devices) is ARM-only: it was skipped on the Razer, which had no translator then
    W.INTERNAL_ARGS=W.INTERNAL_ARGS.replace('xprotectd,rapportd,','xprotectd,')+' -itlawdl'
out=Path('build/trial-26C91')
if out.exists():shutil.rmtree(out)
out.mkdir()
W.OUT=out/'work'
mac,flat,_,layout,args=W.loader('internal')
for x,why in ((new['volume'].encode(),'volume'),(new['group'].encode(),'group'),(b'<string>26C91</string>','version'),(b'BLTRFS02','translator'),(b'Cryptexes-%s','folder')):
    require(x in flat,f'the kernel lacks its {why}')
old=b'368C57E1-2C56-4EE3-8238-AA5CA2E8187D'
require(old not in flat and old not in mac,'the old volume is still named in it')
(out/'MAC.EFI').write_bytes(mac);(out/'FLAT.BIN').write_bytes(flat)
report=dict(kernel=name,volume=new['volume'],group=new['group'],args=args,efi=hashlib.sha256(mac).hexdigest(),flat=hashlib.sha256(flat).hexdigest(),bytes=len(flat))
(out/'trial.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

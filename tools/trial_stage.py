"""The start-up files of the 27.3.1 trial, in build/trial-26C91: MAC.EFI + FLAT.BIN from the kernel named in build/trial-translator.name.
No blade-log here: with it every system call of every program is looked at (rootprobe/darwin27/trace.inc).
The trial's own arguments: the translator from the kernel, its own Cryptexes folder, start-up text, and no "setup is done" mark
(the new system has no account, so Apple's setup must run). Writes only in build/. tools/trial_stick.sh puts them on the USB stick."""
import hashlib,json,shutil,sys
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
W.INTERNAL_ARGS=W.INTERNAL_ARGS.replace(' blade-setup-done=1','')+f' blade-translator=1 blade-cryptexes={new["build"]}'
W.INTERNAL_ARGS+=' blade-idle=4 blade-gpu-rest=1'      # rest for the processor and the graphics part: tried by the owner 2026-12-23, about 1.7 W less
W.INTERNAL_ARGS+=' blade-screen-rest=3'      # a dark screen is not read from memory: about 2.8 W less, measured 2026-12-23 with the setting 2
W.INTERNAL_ARGS+=' blade-model=SurfaceLaptopStudio1964,1'   # the laptop's true name and Microsoft's model number, for programs that show or send the model (Geekbench); macOS wants "letters digits,digits"
if (folder/'BladeThunder.kext').exists():W.INTERNAL_ARGS+=' tblog=1 tblogmode=1'    # Apple's Thunderbolt drivers write what they do into our boot log
W.INTERNAL_ARGS+=' itlwm_he=1'       # Wi-Fi 6: Fix31 of the driver leaves it off without this (newer versions have it on)
if not {'--first','--logo'}&set(sys.argv):W.INTERNAL_ARGS+=' blade-hwp-max=43'               # processor up to 4.3 GHz (it can do 4.8; 3.8 without this), a step at a time with an eye on the heat
W.INTERNAL_ARGS+=' blade-speed-auto=1'            # up to 3.3 GHz every day, 3.8 for heavy work on the charger (darwin27/speed_auto.h); the owner's wish, 2026-12-27
W.INTERNAL_ARGS+=' blade-gpu-clock=1350'            # the owner's wish, 2026-12-22; above the chip's own limit the driver would stay at 200 MHz
if (folder/'NVRM.kext').exists():W.INTERNAL_ARGS+=' -nvrmnogo blade-nv-auto=1'      # the NVIDIA driver loads and sets up the chip's memory window; the chip starts with the first program that the owner lists
# --nv-off: the NVIDIA chip's power is cut after 10 s without a program that uses it (the driver's nvrtd3), by the firmware's own switch for it (SSDT "SsdtGpu", read 2026-12-24)
if '--nv-off' in sys.argv:
    require((folder/'NVRM.kext').exists(),'this kernel has no NVIDIA driver')
    W.INTERNAL_ARGS+=' nvrtd3=1 nvrtd3res=\\_SB.PC00.RP09.PRPD'
# The Wi-Fi driver with AirDrop's direct link, off without this argument (tools/wireless_kexts.py, BLADE_WIFI=awdl)
if (folder/'wifi-awdl').exists():
    require(W.INTERNAL_ARGS.count('xprotectd,rapportd,')==1)
    # rapportd (finds the owner's other devices) is ARM-only: it was skipped on the Razer, which had no translator then
    W.INTERNAL_ARGS=W.INTERNAL_ARGS.replace('xprotectd,rapportd,','xprotectd,')+' -itlawdl'
# The library cache's page checksums (tools/cs4k.py): the installer puts the file on the Preboot volume; without it the start is only slower.
sums=Path('build/cs4k/blade-cs4k');first=hashlib.sha256(sums.read_bytes()[:4096]).hexdigest()
require(b'blade-cs4k' in (folder/'kernel.mount-probe').read_bytes(),'the kernel does not know the checksums file')
W.INTERNAL_ARGS+=f' blade-cs4k={first}'
final=Path('build/trial-26C91');out=Path('build/trial-26C91.new')      # the old one stays until the new one is whole
if out.exists():shutil.rmtree(out)
out.mkdir()
if '--stick' in sys.argv:
    # The first run of a kernel, from the stick (tools/stick_test.sh): TEST.EFI with all its text, MODEL.EFI with the logo, one TEST.BIN for both.
    out=Path('build/stick-test');shutil.rmtree(final.with_name('trial-26C91.new'))
    if out.exists():shutil.rmtree(out)
    out.mkdir();W.OUT=out/'work';sums=[]
    for f,quiet in (('TEST.EFI',False),('MODEL.EFI',True)):
        W.QUIET=quiet;efi,flat,*_=W.loader('internal',args=W.INTERNAL_ARGS if quiet else ' -v'+W.INTERNAL_ARGS,flat='TEST.BIN')
        (out/f).write_bytes(efi);sums.append((efi,f))
    require(b'BLTRFS02' in flat and new['volume'].encode() in flat,'not the kernel for this volume')
    (out/'TEST.BIN').write_bytes(flat);sums.append((flat,'TEST.BIN'))
    (out/'SUMS').write_text(''.join(f'{hashlib.sha256(b).hexdigest()}  {f}\n' for b,f in sums));(out/'name').write_text(name+'\n')
    print('for the stick:',name);sys.exit()
W.OUT=out/'work'
# Our kernel is XNU's DEVELOPMENT configuration. Apple's own switch (osfmk/kern/debug.h, KF_...) turns its checks off, as for Apple's speed measurements: memory compressor sums 0x20, a trace of
# every trap 0x80 and of device access 0x100, 16,588 asserts and the lock checks 0x800, madvise test 0x1000, the calculating units saved and counted twice at every page fault 0x2000,
# 0x4000 (ARM only), a call trace at every reference to a program 0x20000. efi/quiet.h takes it out again in Diagnose Mode.
W.INTERNAL_ARGS+=' validation_disables=0x279a0'
# The memory check on every fifth piece of kernel memory given out: now one in a thousand million. blade-prof=1: tools/kernel_time.py may measure.
W.INTERNAL_ARGS+=' zzc_rate=1000000000 blade-prof=1'
if '--logo' in sys.argv:W.INTERNAL_ARGS+=' blade-start-watch=1'  # the second run: the logo, still 3.8 GHz, and a log in case it stops
if '--first' in sys.argv:W.QUIET=False              # the first run of a kernel: all its text, and nothing that only makes it faster
mac,flat,_,layout,args=W.loader('internal',args=(' -v' if not W.QUIET else '')+W.INTERNAL_ARGS)
for x,why in ((new['volume'].encode(),'volume'),(new['group'].encode(),'group'),(b'<string>26C91</string>','version'),(b'BLTRFS02','translator'),(b'Cryptexes-%s','folder')):
    require(x in flat,f'the kernel lacks its {why}')
old=b'368C57E1-2C56-4EE3-8238-AA5CA2E8187D'
require(old not in flat and old not in mac,'the old volume is still named in it')
require(len(args)<1000,'the start-up arguments are too long')
shutil.copyfile(sums,out/'blade-cs4k')
menu=W.picker();(out/'BOOTX64.EFI').write_bytes(menu)       # the start-up menu, with Diagnose Mode
(out/'MAC.EFI').write_bytes(mac);(out/'FLAT.BIN').write_bytes(flat)
report=dict(kernel=name,volume=new['volume'],group=new['group'],args=args,efi=hashlib.sha256(mac).hexdigest(),flat=hashlib.sha256(flat).hexdigest(),menu=hashlib.sha256(menu).hexdigest(),bytes=len(flat),cs4k=hashlib.sha256(sums.read_bytes()).hexdigest())
(out/'trial.json').write_text(json.dumps(report,indent=2)+'\n')
if final.exists():shutil.rmtree(final)
out.rename(final)
print(json.dumps(report,indent=2))

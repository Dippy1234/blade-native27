"""Exercise real firmware exit through the compiled XNU checkpoint in a VM."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time

from inspect_macho import require
from ovmf_exit import boot_image, ovmf_args
from tcg_handoff import FRAME_BYTES, command, halted_rip, monitor, reply
import vstart

# XNU's cpuid_set_cpufamily() panics "Unsupported CPU" for TCG's default max
# model. TCG cannot supply the Blade's leaf 0x15 ratio that patch 0003 needs,
# so the emulator presents a stock-supported Intel Ice Lake model instead.
XNU_CPU='max,la57=off,pcid=off,vendor=GenuineIntel,family=6,model=126'

CHECKPOINTS={
    'vstart': ('vstart',(),0),
    'idt': ('idt',('IDT',),0),
    'platform': ('platform-entry',('IDT','PLATFORM'),0),
    'tables': ('tables-entry',('IDT','PLATFORM','TABLES'),506),
    'maps': ('maps-entry',('IDT','PLATFORM','TABLES','MAPS'),578),
    'switch': ('switch-entry',('IDT','PLATFORM','TABLES','MAPS','SWITCH'),578),
    'cpu': ('cpu-entry',('IDT','PLATFORM','TABLES','MAPS','SWITCH','CPU'),578),
}
# The clock probe is not listed: XNU's tsc_init asserts on the empty CPUID
# leaf 0x15 under TCG, and the probe admits only the Blade's 120/2 ratio.
# A RAM-backed BAR above XNU's 68 GiB direct map stands in for the Blade's
# high framebuffer. OVMF aligns a 128 GiB 64-bit aperture at 128 GiB.
HIGH_SCREEN=('-object','memory-backend-memfd,id=screen,size=1M,share=on',
             '-device','ivshmem-plain,memdev=screen,addr=0x3',
             '-fw_cfg','name=opt/ovmf/X-PciMmio64Mb,string=131072')


def build(folder,checkpoint):
    folder_name,macros,pages=CHECKPOINTS[checkpoint]
    if checkpoint=='vstart':
        vstart.build()
    else:
        vstart.build(**{checkpoint:True})
    kernel=Path('build')/folder_name
    payload=(kernel/'payload.bin').read_bytes()
    metadata=json.loads((kernel/'kernel.json').read_text())
    entry=metadata['layout']['entry']
    mode=tuple(f'-DBLADE_{macro}' for macro in macros)
    disk,digest=boot_image(folder,('tests/fixtures/ovmf_xnu.c','efi/transition.S'),
         name='QEMU-VSTART.EFI',defines=(f'-DPAYLOAD_BYTES={len(payload)}',f'-DPSTART={entry}',
                                         f'-DVM_TABLE_PAGES={pages}',*mode),
         extras=(kernel/'embed.obj',),fallback_limit=32<<20)
    require((folder/'QEMU-VSTART.EFI').read_bytes().count(payload)==1)
    vstart.run('clang','-Wall','-Wextra','-Werror','-Isrc/xnu/pexpert',*mode,
               '-DSCRATCH=0x1862000','-DSTUB=0x3000000','-DFRAMEBUFFER=0x6000000',
               'tests/fixtures/tcg_args.c','-o',folder/'frame-reference')
    subprocess.run([folder/'frame-reference',folder/'expected.bin'],stdout=subprocess.DEVNULL,check=True)
    return disk,digest,kernel,metadata['bootstrap']['boot_cr3']


def run(folder,disk,kernel,root,extra=()):
    checkpoint=(kernel/'checkpoint.dis').read_text().split('_blade_checkpoint:',1)[1]
    halt_rips={int(pc,16)+1 for pc in re.findall(r'^([a-f0-9]+):\s+f4\s+hlt',checkpoint,re.M)}
    require(halt_rips)
    guest=folder/'guest.log'
    with (folder/'qemu.log').open('wb') as log, subprocess.Popen(
            ovmf_args(folder,disk,XNU_CPU,extra),stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=log,bufsize=0) as vm:
        try:
            require('QMP' in reply(vm.stdout))
            command(vm,'qmp_capabilities')
            deadline=time.monotonic()+35
            while time.monotonic()<deadline:
                trace=guest.read_text(errors='replace')
                if 'FAIL ' in trace:
                    raise RuntimeError(trace)
                if vm.poll() is not None:
                    break
                regs=monitor(vm,'info registers')
                (folder/'registers.txt').write_text(regs)
                rip=halted_rip(regs)
                if rip in halt_rips and f'cr3={root:016x}' in regs.lower():
                    require('OVMF ExitBootServices succeeded' in trace and 'Entering XNU pstart' in trace)
                    framebuffer=re.search(r'^Framebuffer: ([0-9a-f]+)$',trace,re.M)
                    preserved=re.search(r'^Preserved pages in the XNU address range: ([0-9a-f]+)$',trace,re.M)
                    require(framebuffer and preserved)
                    addr=int(framebuffer[1],16)
                    observed=folder/'observed.bin'
                    require(not monitor(vm,f'pmemsave {addr} {FRAME_BYTES} "{observed}"'))
                    require(observed.read_bytes()==(folder/'expected.bin').read_bytes())
                    return dict(rip=hex(rip),cr3=hex(root),preserved_pages=int(preserved[1],16),
                                framebuffer_match=True)
                time.sleep(.1)
            raise RuntimeError(f'No XNU checkpoint. See {guest} and {folder/"registers.txt"}.')
        finally:
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(3)
                except subprocess.TimeoutExpired:
                    vm.kill()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--checkpoint',choices=tuple(CHECKPOINTS),default='vstart')
    options=parser.parse_args()
    os.umask(0o077)
    folder=Path(tempfile.mkdtemp(dir='build',prefix='ovmf-xnu-')).resolve()
    print(folder,flush=True)
    disk,digest,kernel,root=build(folder,options.checkpoint)
    extra=()
    if options.checkpoint in ('switch','cpu'):
        # switch.c activates XNU's IdlePML4 at free_start+505 pages. The fixture
        # ends the boot data at its staged payload plus stack, args, map and tree.
        payload=len((kernel/'payload.bin').read_bytes())
        root=0x100000+payload+8192+4096+256*1024+4096+505*4096
        extra=HIGH_SCREEN
    result=run(folder,disk,kernel,root,extra)
    result.update(checkpoint=options.checkpoint,efi_sha256=digest,
                  payload_sha256=hashlib.sha256((kernel/'payload.bin').read_bytes()).hexdigest())
    (folder/'verified.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))


if __name__=='__main__':
    main()

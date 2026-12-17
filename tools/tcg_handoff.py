"""Run the production transition bytes and linked XNU checkpoint in QEMU TCG."""
import hashlib
import json
import os
from pathlib import Path
import re
import select
import struct
import subprocess
import tempfile
import time

from inspect_macho import require
from transition import validate
import vstart

STUB = 0x3000000
FRAMEBUFFER = 0x4000000000
FRAME_BYTES = 2560 * 40 * 4
NMI_HALT_RIP = STUB+162  # Stop handler at +160, followed by CLI and HLT.


def build(folder):
    vstart.build()
    kernel = Path('build/vstart')
    payload = (kernel/'payload.bin').read_bytes()
    layout = json.loads((kernel/'kernel.json').read_text())
    scratch = 0x100000+len(payload)
    args = scratch+8192
    entry = layout['layout']['entry']
    coff = (kernel/'transition.obj').read_bytes()
    size, start, relocations = struct.unpack_from('<III',coff,36)
    stub = coff[start:start+size]
    require(not relocations and 0x100000<=entry<scratch<args<STUB)
    validate(stub)
    (folder/'transition.bin').write_bytes(stub)
    vstart.run('clang','-Wall','-Wextra','-Werror','-Isrc/xnu/pexpert',
               f'-DSCRATCH={scratch}',f'-DSTUB={STUB}',f'-DFRAMEBUFFER={FRAMEBUFFER}',
               'tests/fixtures/tcg_args.c','-o',folder/'args')
    with (folder/'scratch.bin').open('xb') as file:
        subprocess.run([folder/'args',folder/'expected.bin'],stdout=file,check=True)
    vstart.run('clang','-target','i386-unknown-none-elf','-c',
               f'-DSTUB={STUB}',f'-DARGS={args}',f'-DPSTART={entry}',
               f'-DPAYLOAD_PATH="{(kernel/"payload.bin").resolve()}"',
               f'-DSCRATCH_PATH="{folder/"scratch.bin"}"',f'-DSTUB_PATH="{folder/"transition.bin"}"',
               'tests/fixtures/tcg_start.S','-o',folder/'start.o')
    image = folder/'start.elf'
    vstart.run('ld.lld','-m','elf_i386','-T','tests/fixtures/tcg_layout.ld',
               '-z','max-page-size=4096','-o',image,folder/'start.o')
    # Put Multiboot's identification header in unused ELF header padding.
    # QEMU can then load each PT_LOAD at its intended physical address.
    with image.open('r+b') as file:
        header = file.read(4096)
        require(header[:6]==b'\x7fELF\x01\x01' and header[512:524]==bytes(12))
        start = struct.unpack_from('<I',header,28)[0]
        stride,count = struct.unpack_from('<HH',header,42)
        require(stride==32 and start+count*stride<=512)
        loads = {}
        for pos in range(start,start+count*stride,stride):
            kind,offset,_,physical,filesize,_,_,_ = struct.unpack_from('<8I',header,pos)
            if kind==1:
                require(offset>=4096)
                loads[physical] = filesize
        require(loads[0x100000]==len(payload)+12288 and loads[STUB]==len(stub))
        file.seek(512)
        file.write(struct.pack('<III',0x1badb002,0,(-0x1badb002)&0xffffffff))
    return kernel, layout['bootstrap']['boot_cr3']


def reply(output):
    if not select.select([output], [], [], 5)[0]:
        raise RuntimeError('QEMU monitor timed out')
    line = output.readline()
    if not line:
        raise RuntimeError('QEMU exited. See qemu.log.')
    return json.loads(line)


def command(vm, method, **arguments):
    vm.stdin.write(json.dumps(dict(execute=method, arguments=arguments)).encode()+b'\n')
    vm.stdin.flush()
    while True:
        result = reply(vm.stdout)
        if 'error' in result:
            raise RuntimeError(result['error'])
        if 'return' in result:
            return result['return']


def monitor(vm, text):
    return command(vm,'human-monitor-command',**{'command-line':text})


def halted_rip(registers):
    match = re.search(r'\b(?:RIP|EIP)=([0-9a-fA-F]+).*HLT=1',registers)
    return int(match[1],16) if match else None


def verify_stop_gate(vm, folder):
    command(vm,'inject-nmi')
    deadline = time.monotonic()+3
    while time.monotonic()<deadline:
        registers = monitor(vm,'info registers')
        if halted_rip(registers)==NMI_HALT_RIP:
            (folder/'nmi-registers.txt').write_text(registers)
            return
        time.sleep(.1)
    raise RuntimeError('Injected NMI did not reach the temporary stop handler.')


def launch(folder, kernel, root):
    checkpoint = (kernel/'checkpoint.dis').read_text().split('_blade_checkpoint:',1)[1]
    halt_rips = {int(pc,16)+1 for pc in re.findall(r'^([a-f0-9]+):\s+f4\s+hlt',checkpoint,re.M)}
    require(halt_rips)
    # Only regular binary inputs are loaded. The VM has no disks or network.
    args = ['qemu-system-x86_64','-machine','pc,accel=tcg','-cpu','max,la57=off,pcid=off',
            '-m','128M,slots=1,maxmem=260G','-smp','1',
            '-object','memory-backend-ram,size=16M,id=framebuffer',
            '-device',f'pc-dimm,memdev=framebuffer,addr={FRAMEBUFFER}',
            '-nodefaults','-no-user-config','-nic','none',
            '-display','none','-no-reboot','-qmp','stdio','-kernel',str(folder/'start.elf'),
            '-d','guest_errors,cpu_reset','-D',str(folder/'cpu.log')]
    with (folder/'qemu.log').open('wb') as log, subprocess.Popen(
            args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=log,bufsize=0) as vm:
        try:
            require('QMP' in reply(vm.stdout))
            command(vm,'qmp_capabilities')
            deadline = time.monotonic()+15
            while time.monotonic()<deadline:
                registers = monitor(vm,'info registers')
                (folder/'registers.txt').write_text(registers)
                rip = halted_rip(registers)
                if rip in halt_rips and f'cr3={root:016x}' in registers.lower():
                    response = monitor(vm,f'pmemsave {FRAMEBUFFER} {FRAME_BYTES} "{folder}/observed.bin"')
                    require(not response)
                    require((folder/'observed.bin').read_bytes()==(folder/'expected.bin').read_bytes())
                    verify_stop_gate(vm,folder)
                    return rip
                time.sleep(.1)
            raise RuntimeError(f'No XNU checkpoint before timeout. See {folder}.')
        finally:
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(3)
                except subprocess.TimeoutExpired:
                    vm.kill()


def main():
    os.umask(0o077)
    folder = Path(tempfile.mkdtemp(dir='build',prefix='tcg-handoff-')).resolve()
    print(folder,flush=True)
    kernel,root = build(folder)
    rip = launch(folder,kernel,root)
    result = dict(mode='qemu-tcg',rip=hex(rip),cr3=hex(root),framebuffer=hex(FRAMEBUFFER),
                  framebuffer_match=True,nmi_halt_rip=hex(NMI_HALT_RIP),
                  payload_sha256=hashlib.sha256((kernel/'payload.bin').read_bytes()).hexdigest(),
                  transition_sha256=hashlib.sha256((folder/'transition.bin').read_bytes()).hexdigest())
    (folder/'verified.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()

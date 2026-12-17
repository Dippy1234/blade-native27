"""Verify the EFI exit and map-key retry against disposable OVMF firmware."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

from image import make_esp
from inspect_macho import require
from pe import verify
from readback import check
from tcg_handoff import command, halted_rip, monitor, reply
from vstart import run


def boot_image(folder,sources=('tests/fixtures/ovmf_exit.c','tests/fixtures/ovmf_legacy.S','efi/transition.S'),
               name='OVMF-EXIT.EFI',*,defines=(),extras=(),fallback_limit=1048576):
    efi = folder/name
    objects = list(extras)
    for source in sources:
        obj = folder/(Path(source).stem+'.obj')
        objects.append(obj)
        run('clang','--target=x86_64-pc-windows-msvc','-Wall','-Wextra','-Werror','-O2',
            '-ffreestanding','-fshort-wchar','-mno-red-zone','-fno-stack-protector',
            '-Isrc/xnu/pexpert',*defines,'-c',source,'-o',obj)
    run('lld-link','/timestamp:0','/nodefaultlib','/machine:x64','/subsystem:efi_application',
        '/entry:efi_main','/base:0x10000000','/out:'+str(efi),*objects)
    loader = efi.read_bytes()
    verify(loader)
    esp = folder/'esp.img'
    with esp.open('xb') as file:
        file.truncate(64 << 20)
    data = make_esp(esp,loader,None)
    disk = folder/'boot.img'
    with disk.open('xb') as file:
        file.truncate(68 << 20)
    subprocess.run(['sfdisk','--no-reread','--no-tell-kernel',disk],check=True,
                   input='label: gpt\nstart=2048,size=131072,type=U\n',text=True,
                   capture_output=True)
    with disk.open('r+b') as file:
        file.seek(1 << 20)
        file.write(data)
    check(disk,efi,fallback_limit=fallback_limit)
    return disk, hashlib.sha256(loader).hexdigest()


def verify_legacy_nmi(vm, folder, registers):
    idtr = re.search(r'\bIDT=\s+([a-fA-F0-9]+)\s+000001ff\b',registers)
    require(idtr)
    address = int(idtr[1],16)+2*8
    saved = folder/'legacy-nmi-gate.bin'
    require(not monitor(vm,f'pmemsave {address} 8 "{saved}"'))
    raw = saved.read_bytes()
    require(len(raw)==8)
    gate = int.from_bytes(raw,'little')
    require((gate>>16)&0xffffffff==0x8e000050)
    handler = (gate&0xffff)|((gate>>48)<<16)
    command(vm,'inject-nmi')
    deadline = time.monotonic()+3
    while time.monotonic()<deadline:
        state = monitor(vm,'info registers')
        if halted_rip(state)==handler+2:
            (folder/'nmi-registers.txt').write_text(state)
            return handler+2
        time.sleep(.1)
    raise RuntimeError('Injected NMI did not reach the 32-bit stop handler.')


def ovmf_args(folder,disk,cpu='max,la57=off,pcid=off',extra=()):
    firmware = Path('/usr/share/edk2/x64')
    vars_file = folder/'vars.fd'
    shutil.copyfile(firmware/'OVMF_VARS.4m.fd',vars_file)
    trace = folder/'guest.log'
    return ['qemu-system-x86_64','-machine','q35,smm=off,accel=tcg',
            '-cpu',cpu,'-m','512M','-smp','1','-nodefaults',
            '-no-user-config','-nic','none','-display','none','-no-reboot',
            '-device','qemu-xhci,addr=0x2','-device','usb-storage,drive=boot,bootindex=1',
            '-drive',f'if=pflash,format=raw,readonly=on,file={firmware}/OVMF_CODE.4m.fd',
            '-drive',f'if=pflash,format=raw,file={vars_file}',
            '-drive',f'if=none,format=raw,readonly=on,id=boot,file={disk}',
            '-debugcon',f'file:{trace}','-qmp','stdio',
            '-d','guest_errors,cpu_reset','-D',str(folder/'cpu.log'),*extra]


def launch(folder, disk):
    trace = folder/'guest.log'
    args = ovmf_args(folder,disk)
    with (folder/'qemu.log').open('wb') as log, subprocess.Popen(
            args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=log,bufsize=0) as vm:
        try:
            require('QMP' in reply(vm.stdout))
            command(vm,'qmp_capabilities')
            deadline = time.monotonic()+30
            while time.monotonic()<deadline:
                lines = trace.read_text(errors='replace').splitlines()
                if any(line.startswith('FAIL ') for line in lines):
                    raise RuntimeError('\n'.join(lines))
                if 'Legacy checkpoint verified boot arguments, CPU mode and idle xHCI' in lines:
                    registers = monitor(vm,'info registers')
                    match = re.search(r'\bCR0=([a-fA-F0-9]+)',registers)
                    if halted_rip(registers) is not None:
                        require(match and not (int(match[1],16)&0x80000000))
                        require('CS =0050' in registers and len(lines)==6)
                        require(lines[1:5]==['ACPI-only EFI table prepared before exit',
                                             'Boot xHCI detached before firmware exit',
                                             'OVMF rejected the stale map key',
                                             'OVMF accepted the refreshed map key'])
                        (folder/'registers.txt').write_text(registers)
                        return lines, verify_legacy_nmi(vm,folder,registers)
                if vm.poll() is not None:
                    break
                time.sleep(.1)
            raise RuntimeError(f'No legacy checkpoint. See {trace}.')
        finally:
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(3)
                except subprocess.TimeoutExpired:
                    vm.kill()


def main():
    os.umask(0o077)
    folder = Path(tempfile.mkdtemp(dir='build',prefix='ovmf-exit-')).resolve()
    print(folder,flush=True)
    disk,digest = boot_image(folder)
    lines,nmi_rip = launch(folder,disk)
    result = dict(efi_sha256=digest,observations=lines,nmi_halt_eip=hex(nmi_rip))
    (folder/'verified.json').write_text(json.dumps(result,indent=2)+'\n')
    print('\n'.join(lines))
    print('Injected NMI reached the legacy stop handler at',hex(nmi_rip))


if __name__ == '__main__':
    main()

"""Test boot xHCI disconnect and reconnect in a disposable OVMF machine."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

from inspect_macho import require
from ovmf_exit import boot_image, ovmf_args
from tcg_handoff import command, reply

EXPECTED = [
    'Verified QEMU xHCI from the loaded image device path',
    'Firmware removed the xHCI driver and bus mastering is clear',
    'Firmware reconnected xHCI and read the original FAT partition',
]


def execute(folder,disk):
    with (folder/'qemu.log').open('wb') as log, subprocess.Popen(
            ovmf_args(folder,disk), stdin=subprocess.PIPE,stdout=subprocess.PIPE,
            stderr=log,bufsize=0) as vm:
        try:
            require('QMP' in reply(vm.stdout))
            command(vm,'qmp_capabilities')
            deadline=time.monotonic()+30
            while time.monotonic()<deadline:
                if vm.poll() is not None:
                    raise RuntimeError('QEMU exited. See qemu.log.')
                lines=(folder/'guest.log').read_text(errors='replace').splitlines()
                if lines==EXPECTED:
                    return lines
                if any(line.startswith('FAIL') for line in lines):
                    raise RuntimeError('\n'.join(lines))
                time.sleep(.1)
            raise RuntimeError('USB rehearsal timed out. See guest.log and qemu.log.')
        finally:
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(3)
                except subprocess.TimeoutExpired:
                    vm.kill()


def main():
    os.umask(0o077)
    folder=Path(tempfile.mkdtemp(dir='build',prefix='ovmf-usb-')).resolve()
    print(folder,flush=True)
    disk,digest=boot_image(folder,('tests/fixtures/ovmf_usb.c',),name='OVMF-USB.EFI')
    lines=execute(folder,disk)
    (folder/'verified.json').write_text(json.dumps(dict(efi_sha256=digest,observations=lines),indent=2)+'\n')
    print('\n'.join(lines))


if __name__=='__main__':
    main()

"""Build the returning isolation rehearsal and exercise it under OVMF.

The Blade build targets the RZ09-0409 functions in entry/isolate.h. The
OVMF build (-DISOLATE_QEMU) runs the same code against an emulated NVMe
behind a root port, a second xHCI and ICH9 AHCI. No disk or firmware writes.
"""
import argparse,hashlib,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path
from inspect_macho import require
from ovmf_exit import boot_image
from reserve_test import audit
import pe

OUT=Path('build/isolate-test')
FLAGS=('--target=x86_64-pc-windows-msvc','-Wall','-Wextra','-Werror','-O2','-ffreestanding',
       '-fshort-wchar','-mno-red-zone','-fno-stack-protector')

def build():
    OUT.mkdir(exist_ok=True)
    obj,efi=OUT/'isolate.obj',OUT/'ISOLATE.EFI'
    subprocess.run(['clang',*FLAGS,'-c','entry/isolate_test.c','-o',obj],check=True)
    subprocess.run(['lld-link','/timestamp:0','/nodefaultlib','/machine:x64','/subsystem:efi_application',
                    '/entry:efi_main','/base:0x10000000','/out:'+str(efi),obj],check=True)
    pe.verify(efi.read_bytes())
    (OUT/'isolate.dis').write_text(audit(obj,efi))
    return efi

def build_entry(paired=Path('build/root-mount-5vq5t5su')):
    """Rebuild the collection entry EFI with isolation against a paired build."""
    import struct
    from system_image import compile_bound_efi
    out=Path('build/apfs-entry-isolated')
    out.mkdir(exist_ok=True)
    for name in ('binding.h','range.h','transition.obj'):
        shutil.copyfile(paired/name,out/name)
    meta=json.loads((paired/'kernel.json').read_text())
    layout=json.loads((paired/'collection/layout.json').read_text())
    entry=meta['rip']-layout['base']+0x100000
    efi=compile_bound_efi(out,out/'binding.h',out/'range.h',
        ['-DBLADE_ACPI_SNAPSHOT','-DBLADE_COLLECTION_ENTRY',f'-DBLADE_ENTRY={entry}'],
        name='APFS-ENTRY',objects=[out/'transition.obj'])
    data=efi.read_bytes()
    pe.verify(data)
    raw=(out/'transition.obj').read_bytes()
    size,offset,_=struct.unpack_from('<III',raw,36)
    require(data.count(raw[offset:offset+size])==1)
    require('Arch NVMe 2:0.0'.encode('utf-16le') in data and 'macOS starts in 3 seconds. Any key cancels.'.encode('utf-16le') in data)
    return efi

def policy():
    binary=Path('build/test-isolate-policy')
    subprocess.run(['clang','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-fshort-wchar',
                    'tests/isolate_policy.c','-o',binary],check=True)
    subprocess.run([binary],check=True,timeout=5)

def ovmf():
    os.umask(0o077)
    folder=Path(tempfile.mkdtemp(dir='build',prefix='isolate-ovmf-')).resolve()
    disk,digest=boot_image(folder,('entry/isolate_test.c',),name='ISOLATE.EFI',defines=('-DISOLATE_QEMU',))
    nvme=folder/'nvme.img'
    with nvme.open('xb') as f:f.truncate(16<<20)
    firmware=Path('/usr/share/edk2/x64')
    shutil.copyfile(firmware/'OVMF_VARS.4m.fd',folder/'vars.fd')
    console=folder/'console.log'
    args=['qemu-system-x86_64','-machine','q35,smm=off,accel=tcg','-cpu','max,la57=off,pcid=off',
          '-m','512M','-smp','1','-nodefaults','-no-user-config','-nic','none','-display','none',
          '-no-reboot','-device','qemu-xhci,addr=0x2','-device','usb-storage,drive=boot,bootindex=1',
          '-device','pcie-root-port,id=rp,bus=pcie.0,addr=0x1,chassis=1',
          '-device','nvme,serial=isolate,drive=nv,bus=rp,bootindex=2',
          '-device','qemu-xhci,id=kbdhc,addr=0x4','-device','usb-kbd,bus=kbdhc.0',
          '-drive',f'if=pflash,format=raw,readonly=on,file={firmware}/OVMF_CODE.4m.fd',
          '-drive',f'if=pflash,format=raw,file={folder/"vars.fd"}',
          '-drive',f'if=none,format=raw,readonly=on,id=boot,file={disk}',
          '-drive',f'if=none,format=raw,id=nv,file={nvme}',
          '-serial',f'file:{console}']
    with subprocess.Popen(args,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,
                          stderr=(folder/'qemu.log').open('wb')) as vm:
        try:
            deadline=time.monotonic()+120
            while time.monotonic()<deadline and vm.poll() is None:
                text=console.read_bytes().decode('utf-8','replace') if console.exists() else ''
                if 'Returning in' in text:break
                time.sleep(.5)
        finally:
            vm.terminate()
            vm.wait(5)
    text=re.sub(r'\x1b\[[0-9;]*[A-Za-z]','',console.read_bytes().decode('utf-8','replace'))
    report=text[text.find('BLADE 27 | Isolation'):]
    require('BLADE 27 | Isolation' in text and 'Returning in' in report)
    result=re.search(r'^(PASS|REVIEW|FAIL) - .*$',report,re.M)
    require(result)
    # The protected disk stand-in must still be all zeros: no write reached it.
    with nvme.open('rb') as f:
        untouched=not any(f.read())
    require(untouched)
    summary=dict(efi_sha256=digest,result=result[0].strip(),nvme_untouched=untouched)
    (folder/'report.txt').write_text(report)
    (folder/'verified.json').write_text(json.dumps(summary,indent=2)+'\n')
    return folder,summary,report

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ovmf',action='store_true',help='also run the QEMU build under OVMF')
    options=parser.parse_args()
    efi=build()
    print(efi,len(efi.read_bytes()),hashlib.sha256(efi.read_bytes()).hexdigest())
    if options.ovmf:
        folder,summary,report=ovmf()
        print(folder);print(report.split('Returning in')[0].strip());print(json.dumps(summary))

if __name__=='__main__':main()

"""Build the returning collection memory test and exercise it under OVMF.

The range end comes from the paired APFS collection's range.h so the test
claims exactly what efi/collection.h claims. No disk or firmware writes.
"""
import argparse,hashlib,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path
from inspect_macho import require
from ovmf_exit import boot_image
import pe

PAIRED=Path('build/root-mount-5vq5t5su')
OUT=Path('build/reserve-test')

def range_end(folder=PAIRED):
    found=re.findall(r'^#define BLADE_SURVEY_END (0x[0-9a-f]+)ULL$',(folder/'range.h').read_text(),re.M)
    require(len(found)==1)
    end=int(found[0],16)
    require(end%4096==0 and 0x100000<end<=256<<20)
    return end

def flags(end):
    return ('--target=x86_64-pc-windows-msvc','-Wall','-Wextra','-Werror','-O2','-ffreestanding',
            '-fshort-wchar','-mno-red-zone','-fno-stack-protector',f'-DRANGE_END={end:#x}ULL')

def audit(obj,efi):
    dis=subprocess.check_output(['llvm-objdump','-d',obj],text=True)
    # Returning only: no halt, no MSR or control-register writes, no transition.
    for bad in ('hlt','wrmsr','mov\t%rax, %cr','blade_transition','lgdt','lidt'):
        require(bad not in dis)
    data=efi.read_bytes()
    require(b'ExitBootServices' not in data)
    # Boot Services slot 26 is ExitBootServices: no load from offset 24+26*8.
    require(not re.search(r'\b0xe8\(%r(?!sp|bp)',dis))
    return dis

def build():
    end=range_end()
    OUT.mkdir(exist_ok=True)
    obj,efi=OUT/'reserve.obj',OUT/'RESERVE.EFI'
    subprocess.run(['clang',*flags(end),'-c','entry/reserve.c','-o',obj],check=True)
    subprocess.run(['lld-link','/timestamp:0','/nodefaultlib','/machine:x64','/subsystem:efi_application',
                    '/entry:efi_main','/base:0x10000000','/out:'+str(efi),obj],check=True)
    pe.verify(efi.read_bytes())
    (OUT/'reserve.dis').write_text(audit(obj,efi))
    return end,efi

def ovmf(memory,end=None):
    os.umask(0o077)
    folder=Path(tempfile.mkdtemp(dir='build',prefix='reserve-ovmf-')).resolve()
    end=end or range_end()
    disk,digest=boot_image(folder,('entry/reserve.c',),name='RESERVE.EFI',
                           defines=(f'-DRANGE_END={end:#x}ULL',))
    firmware=Path('/usr/share/edk2/x64')
    shutil.copyfile(firmware/'OVMF_VARS.4m.fd',folder/'vars.fd')
    console=folder/'console.log'
    args=['qemu-system-x86_64','-machine','q35,smm=off,accel=tcg','-cpu','max,la57=off,pcid=off',
          '-m',memory,'-smp','1','-nodefaults','-no-user-config','-nic','none','-display','none',
          '-no-reboot','-device','qemu-xhci,addr=0x2','-device','usb-storage,drive=boot,bootindex=1',
          '-drive',f'if=pflash,format=raw,readonly=on,file={firmware}/OVMF_CODE.4m.fd',
          '-drive',f'if=pflash,format=raw,file={folder/"vars.fd"}',
          '-drive',f'if=none,format=raw,readonly=on,id=boot,file={disk}',
          '-serial',f'file:{console}']
    with subprocess.Popen(args,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,
                          stderr=(folder/'qemu.log').open('wb')) as vm:
        try:
            deadline=time.monotonic()+90
            while time.monotonic()<deadline and vm.poll() is None:
                text=console.read_bytes().decode('utf-8','replace') if console.exists() else ''
                if 'Returning in' in text:break
                time.sleep(.5)
        finally:
            vm.terminate()
            vm.wait(5)
    text=re.sub(r'\x1b\[[0-9;]*[A-Za-z]','',console.read_bytes().decode('utf-8','replace'))
    report=text[text.find('BLADE 27 | Collection'):]
    require('BLADE 27 | Collection' in text and 'Returning in' in report)
    result=re.search(r'^(PASS|FAIL) - .*$',report,re.M)
    require(result)
    summary=dict(memory=memory,range_end=hex(end),efi_sha256=digest,result=result[0].strip())
    (folder/'verified.json').write_text(json.dumps(summary,indent=2)+'\n')
    (folder/'report.txt').write_text(report)
    return folder,summary,report

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ovmf',nargs='*',default=(),metavar='MEMORY',help='also boot under OVMF with these RAM sizes')
    parser.add_argument('--test-end',type=lambda x:int(x,0),
                        help='OVMF only: a smaller range end to exercise the PASS path')
    options=parser.parse_args()
    end,efi=build()
    print(efi,len(efi.read_bytes()),hashlib.sha256(efi.read_bytes()).hexdigest(),hex(end))
    for memory in options.ovmf:
        folder,summary,report=ovmf(memory,options.test_end)
        print(folder);print(report.split('Returning in')[0].strip());print(json.dumps(summary))

if __name__=='__main__':main()

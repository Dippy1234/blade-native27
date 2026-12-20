"""Boot the exact Micron collection in a diskless KVM guest and report where XNU stops.

The guest sees this laptop's CPU model, OVMF's ACPI tables, a high 2560x1440
framebuffer and the production boot arguments. It has no Arch or Micron disk,
so "external volume timeout" is the furthest a working kernel can get.
"""
import argparse,bisect,hashlib,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
import usb_acpi
from inspect_macho import require
from ovmf_exit import boot_image
from tcg_handoff import command,monitor,reply
import micron_stage as stage

STAGE=0x40000000
PAIRED=stage.PAIRED
VIRT=0xffffff8000000000
WIDTH,HEIGHT=2560,1440

def symbols():
    rows=[l.split() for l in subprocess.check_output(['llvm-nm','-n',PAIRED/'kernel.mount-probe'],text=True).splitlines()]
    rows=[(int(r[0],16),r[2]) for r in rows if len(r)==3]
    return [r[0] for r in rows],[r[1] for r in rows],{n:a for a,n in rows}

def name(table,address):
    i=bisect.bisect_right(table[0],address)-1
    return f'{table[1][i]}+{address-table[0][i]:#x}' if i>=0 and address-table[0][i]<0x100000 else hex(address)

def build(folder,payload,extra=()):
    source=Path('efi/rehearsal.h').read_text().replace('#include "','#include "../../efi/')
    old='return loader_pages_owned(map,n,stride,version,BLADE_MAP_CAP,BLADE_SURVEY_END);'
    require(source.count(old)==1)
    (folder/'rehearsal_stage.h').write_text(
        f'enum {{STAGE={STAGE:#x},RANGE=BLADE_SURVEY_END-0x100000}};\n'+
        source.replace(old,'return loader_range_owned(map,n,stride,version,BLADE_MAP_CAP,STAGE,STAGE+RANGE);')
        .replace('../../efi/',str(Path('efi').resolve())+'/'))
    checksum=0
    for (word,) in struct.iter_unpack('<Q',payload):
        checksum=((checksum<<1|checksum>>63)&(2**64-1))^word
    meta=json.loads((PAIRED/'kernel.json').read_text())
    layout=json.loads((PAIRED/'collection/layout.json').read_text())
    entry=meta['rip']-layout['base']+0x100000
    disk,_=boot_image(folder,('tests/fixtures/ovmf_collection.c','efi/transition.S'),name='VM-COLLECTION.EFI',
        defines=('-I'+str(folder),'-I'+str(PAIRED),
                 '-DBLADE_ACPI_SNAPSHOT','-DBLADE_COLLECTION_ENTRY','-DBLADE_STOP_ON_PANIC',
                 f'-DBLADE_ENTRY={entry}',f'-DPAYLOAD_SUM={checksum:#x}ULL','-Wno-unused-function',*extra))
    return disk

def launch(folder,disk,payload,cpus,seconds,system=None,dump=False,gdb=False,iommu=False,msi=False,uas=False,ports=None,hid=False,scratch=False,idle=0,until='',accel='kvm',typing=None):
    table=symbols()
    shim=folder/'cpuid15.so'
    subprocess.run(['clang','-shared','-fPIC','-Wall','-Werror','-O2','tests/fixtures/cpuid15.c','-o',shim],check=True)
    fw=Path('/usr/share/edk2/x64')
    shutil.copyfile(fw/'OVMF_VARS.4m.fd',folder/'vars.fd')
    screen=folder/'screen.raw'
    ssdt=folder/'usb-ports.aml'
    with screen.open('xb') as f:f.truncate(16<<20)
    args=['qemu-system-x86_64','-machine',f'q35,smm=off,accel={accel}','-cpu','host,hypervisor=off,migratable=no',
          '-uuid','b1ade27b-0000-4000-8000-000000000001', # a test identity, not this laptop's
          '-m','2G' if dump else '8G','-smp',f'{cpus},cores={cpus//2},threads=2' if cpus>1 else '1','-nodefaults','-no-user-config','-nic','none','-display','none','-action','reboot=shutdown,shutdown=pause',
          *(['-device','intel-iommu,intremap=off'] if iommu else []),
          '-device','qemu-xhci,addr=0x2'+(',msix=off,msi=on' if msi else ''),'-device','usb-storage,drive=boot,bootindex=1',
          '-drive',f'if=pflash,format=raw,readonly=on,file={fw}/OVMF_CODE.4m.fd',
          '-drive',f'if=pflash,format=raw,file={folder/"vars.fd"}',
          '-drive',f'if=none,format=raw,readonly=on,id=boot,file={disk}',
          '-object',f'memory-backend-file,id=screen,size=16M,share=on,mem-path={screen}',
          '-device','ivshmem-plain,memdev=screen,addr=0x3',
          '-fw_cfg','name=opt/ovmf/X-PciMmio64Mb,string=131072',
          '-device',f'loader,file={payload.resolve()},addr={STAGE:#x},force-raw=on',
          *([*(['-device','usb-uas,id=uas','-device','scsi-hd,bus=uas.0,drive=system'] if uas else ['-device','usb-storage,drive=system']),'-drive',
             f'if=none,format=raw,{"snapshot=on" if scratch else "readonly=on"},id=system,file={system.resolve(strict=True)}'] if system else []),
          *(['-acpitable',f'file={ssdt}'] if ports else []),
          *(['-device','usb-kbd','-device','usb-tablet'] if hid else []),
          *(['-gdb',f'unix:{folder/"gdb.sock"},server=on,wait=off'] if gdb else []),
          '-serial',f'file:{folder/"serial.log"}','-debugcon',f'file:{folder/"guest.log"}','-qmp','stdio']
    if ports:ssdt.write_bytes(usb_acpi.table({'missing':None,'usb-a':3,'usb-c':9}[ports]))
    env=dict(os.environ,LD_PRELOAD=str(shim),TMPDIR=str(folder))   # TMPDIR: the --scratch layer
    trail=[]
    with (folder/'qemu.log').open('wb') as log,subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                                                                stderr=log,bufsize=0,env=env) as vm:
        try:
            require('QMP' in reply(vm.stdout))
            command(vm,'qmp_capabilities')
            end=time.monotonic()+seconds
            same=faults=0
            shown,changed=None,time.monotonic()
            regs=''
            while time.monotonic()<end and vm.poll() is None:
                try:regs=monitor(vm,'info registers')
                except (RuntimeError,BrokenPipeError):break
                guest=(folder/'guest.log').read_text(errors='replace')
                if 'FAIL ' in guest:break
                if until and until in guest:break
                if typing and typing[0] in guest:
                    time.sleep(5)   # the password field takes the keys a moment after the mark
                    for key in typing[1]:
                        monitor(vm,'sendkey '+{' ':'spc','.':'ret'}.get(key,key))
                        time.sleep(.15)
                    print('typed',flush=True)
                    typing=None
                if idle:
                    frame=hashlib.sha256(screen.read_bytes()).digest(),(folder/'serial.log').stat().st_size,len(guest)
                    if frame!=shown:shown,changed=frame,time.monotonic()
                    elif time.monotonic()-changed>idle:break
                state=command(vm,'query-status')
                stopped=not state['running'] and not (gdb and state['status'] in ('debug','paused'))
                rip=int(re.search(r'[RE]IP=([0-9a-f]+)',regs)[1],16)
                where=name(table,rip)
                if not trail or trail[-1]!=where:trail.append(where)
                if 'Entering XNU' in guest:
                    spin=where.split('+')[0] in ('_panic_spin_forever','_cpu_pause')
                    same=same+1 if spin else 0
                    stuck=len(trail)>1 and where==trail[-1] and ('_double_fault' in where or where.startswith('0xfffff689'))
                    faults=faults+1 if stuck else 0
                    if same>15 or faults>15:break
                if stopped:
                    regs=monitor(vm,'info registers')
                    trail+=['VM reset',name(table,int(re.search(r'[RE]IP=([0-9a-f]+)',regs)[1],16))]
                    break
                time.sleep(.2)
            (folder/'registers.txt').write_text(regs)
            if vm.poll() is None:
                monitor(vm,f'pmemsave 0x100000 {0x4756000-0x100000} "{folder/"memory.bin"}"')
                if iommu:print('IOMMU global status',monitor(vm,'xp /1wx 0xfed9001c').strip())
                if dump:monitor(vm,f'pmemsave 0 {2<<30} "{folder/"ram.bin"}"')
                for item in ('_debug_buf','_msgbufc'):
                    if item in table[2]:
                        monitor(vm,f'pmemsave {table[2][item]-VIRT} 131072 "{folder/(item[1:]+".bin")}"')
                for item in ('_debug_buf_ptr','_debug_buf_base','_msgbufp','_panicDebugging','_debugger_panic_str'):
                    if item in table[2]:print(item,monitor(vm,f'xp /2gx {table[2][item]-VIRT:#x}').strip())
                stack=re.search(r'RSP=([0-9a-f]+)',regs)
                if stack:
                    words=re.findall(r'0x([0-9a-f]{16})',monitor(vm,f'x /400gx 0x{stack[1]}'))
                    calls=[name(table,int(w,16)) for w in words if int(w,16)>=table[2]['_vstart']-0x100000 and
                           int(w,16)<VIRT+0x1000000]
                    (folder/'stack.txt').write_text('\n'.join(calls)+'\n')
            exited=vm.poll()
        finally:
            if vm.poll() is None:
                vm.terminate()
                vm.wait(10)
    raw=screen.read_bytes()[:WIDTH*HEIGHT*4]
    subprocess.run(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','bgr0','-s',f'{WIDTH}x{HEIGHT}','-i','-',
                    '-frames:v','1',folder/'screen.png'],input=raw,check=True)
    return dict(guest=(folder/'guest.log').read_text(errors='replace').splitlines()[-4:],exited=exited,
                screen_pixels=sum(1 for i in range(0,len(raw),64) if raw[i:i+3]!=b'\0\0\0'),
                trail=trail[-25:],registers=regs.splitlines()[:8])

def main():
    global PAIRED
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cpus',type=int,default=1)
    p.add_argument('--seconds',type=int,default=90)
    p.add_argument('--paired',type=Path,default=PAIRED,help='root_mount.py build folder')
    p.add_argument('--system',type=Path,help='private system image, attached read-only as a USB disk')
    p.add_argument('--dump',action='store_true',help='use 2 GiB of RAM and save all of it as ram.bin')
    p.add_argument('--iommu',action='store_true',help='add an Intel IOMMU and print its global status (bit 31: translating)')
    p.add_argument('--msi',action='store_true',help='give the USB controller MSI only, like the Blade')
    p.add_argument('--uas',action='store_true',help='attach the system disk over USB Attached SCSI')
    p.add_argument('--ports',choices=('missing','usb-a','usb-c'),help='describe the USB ports in ACPI, like laptop firmware')
    p.add_argument('--bsd-wait',type=int,default=0,help='VM-only kernels: milliseconds to hold back the BSD resource')
    p.add_argument('--args',default='',help='extra XNU boot arguments, this VM run only')
    p.add_argument('--jam',action='store_true',help='VM-only kernels: block driver matching on IOResources')
    p.add_argument('--scratch',action='store_true',help='let the guest write to a temporary layer; the image stays untouched')
    p.add_argument('--idle',type=int,default=0,help='stop once nothing on the screen, serial.log or guest.log has changed for this many seconds')
    p.add_argument('--until',default='',help='stop once this text is in guest.log, where VM-only kernels put their blade- lines')
    p.add_argument('--type',nargs=2,metavar=('MARK','KEYS'),help='with --hid: once MARK is in guest.log, type KEYS (a-z, 0-9, space; a dot is Return)')
    p.add_argument('--hid',action='store_true',help='add a USB keyboard and tablet')
    p.add_argument('--gdb',action='store_true',help='offer a private gdb socket in the result folder')
    p.add_argument('--wait',type=int,default=0,help='VM-only kernels: milliseconds to hold back the boot volume request')
    o=p.parse_args()
    require(re.fullmatch(r'[\w=. ,/-]*',o.args))
    require(not o.type or (o.hid and re.fullmatch(r'[a-z0-9 .]+',o.type[1])))
    require(not o.system or (o.system.is_file() and o.system.resolve().is_relative_to(Path('build').resolve())))
    PAIRED=o.paired
    payload=PAIRED/'collection/zero-slide.bin'
    os.umask(0o077)
    folder=Path(tempfile.mkdtemp(dir='build',prefix='vm-collection-')).resolve()
    print(folder,flush=True)
    disk=build(folder,payload.read_bytes(),(f'-DBLADE_EXTRA_ARGS=" blade-wait={o.wait} blade-bsd-wait={o.bsd_wait} blade-jam={int(o.jam)}'+(' '+o.args if o.args else '')+'"',) if o.wait or o.bsd_wait or o.jam or o.args else ())
    result=launch(folder,disk,payload,o.cpus,o.seconds,o.system,o.dump,o.gdb,o.iommu,o.msi,o.uas,o.ports,o.hid,o.scratch,o.idle,o.until,typing=o.type)
    (folder/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=1))

if __name__=='__main__':main()

"""Build the returning XNU RAM test independently of the halt probes."""
import hashlib,struct,subprocess
import vstart
from inspect_macho import require
import pe

def build():
    vstart.build()
    src=vstart.b/'vstart'
    out=vstart.b/'staging'
    out.mkdir(exist_ok=True)
    import json
    entry=json.loads((src/'kernel.json').read_text())['layout']['entry']
    payload=(src/'payload.bin').read_bytes()
    target=out/'STAGE.EFI'
    vstart.run('clang','--target=x86_64-pc-windows-msvc','-c','-DBLADE_RETURN_ONLY',
        '-Isrc/xnu/pexpert',f'-DPAYLOAD_BYTES={len(payload)}',f'-DPSTART={entry}',
        '-O2','-ffreestanding','-fshort-wchar','-mno-red-zone','-fno-stack-protector',
        '-Wall','-Wextra','-Werror','entry/loader.c','-o',out/'loader.obj')
    vstart.run('lld-link','/timestamp:0','/nodefaultlib','/machine:x64','/subsystem:efi_application',
        '/entry:efi_main','/base:0x10000000','/out:'+str(target),out/'loader.obj',src/'embed.obj')
    data=target.read_bytes()
    pe.verify(data)
    opt=struct.unpack_from('<I',data,60)[0]+24
    require(all(struct.unpack_from('<II',data,opt+112+5*8)))
    require(data.count(payload)==1 and 'HALT'.encode('utf-16le') not in data)
    dis=subprocess.check_output(['llvm-objdump','-d',out/'loader.obj'],text=True)
    require('blade_transition' not in dis and 'hlt' not in dis)
    (out/'loader.dis').write_text(dis)
    print(target,len(data),hashlib.sha256(data).hexdigest())

if __name__=='__main__':build()

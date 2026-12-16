"""Build an isolated entry-and-halt diagnostic. No deployment or execution."""
import difflib, hashlib, json, shutil, struct, subprocess as sp
from pathlib import Path
from entry_dryrun import dryrun
from inspect_macho import inspect, require
from link_diagnostic import flags, ld
from research_members import link_inputs
from verify_collection import bootstrap
from transition import validate
import pe

b=Path('build').resolve()
out=b/'vstart'
research=b/'iig-research'

def run(*args):
    sp.run(args,check=True)

def kernel():
    out.mkdir(exist_ok=True)
    src=Path('src/xnu/osfmk/i386/i386_init.c')
    orig=src.read_text()
    needle='vstart(vm_offset_t boot_args_start)\n{\n'
    require(orig.count(needle)==1)
    modified=orig.replace(needle,needle+'''\tstruct boot_args;
\textern void blade_checkpoint(const struct boot_args *);
\tblade_checkpoint((const struct boot_args *)boot_args_start);
''')
    local=out/src.name
    local.write_text(modified)
    (out/'checkpoint.patch').write_text(''.join(difflib.unified_diff(
        orig.splitlines(True),modified.splitlines(True),fromfile=str(src),tofile=str(local))))
    opts=json.loads((b/'entry/flags.json').read_text())
    require(opts[:3]==['clang','-target','x86_64-apple-macos26'])
    obj=out/'i386_init.o'
    run(*opts,'-include','meta_features.h','-std=gnu17','-I'+str(src.parent),
        '-fno-stack-protector','-c',local,'-o',obj)
    archive=out/'intel.a'
    shutil.copyfile(b/'blade-cpu/intel.a',archive)
    run('llvm-ar','rcsD',archive,obj)
    require(sp.check_output(['llvm-ar','p',archive,obj.name])==obj.read_bytes())
    marker=out/'marker.o'
    run(*opts[:3],'-fno-stack-protector','-ffreestanding','-mno-red-zone','-mno-sse',
        '-mno-sse2','-mno-mmx','-mkernel','-O2','-Isrc/xnu/pexpert','-c','entry/marker.c','-o',marker)
    sym=research/'symbolsets'
    path=out/'kernel'
    with (out/'link.log').open('w') as log:
        sp.run([ld,*flags,'-alias_list',sym/'all-alias.exp','-sectcreate','__LINKINFO',
                '__symbolsets',sym/'symbolsets.plist','-segprot','__LINKINFO','r--','r--',
                '-map',out/'kernel.map','-o',path,'-force_load',archive,marker,
                *link_inputs(b,research)],stderr=log,check=True)
    meta=inspect(str(path))
    raw=path.read_bytes()
    layout=dryrun(meta,raw)
    image=bytearray(layout['simulated_bytes']-0x100000)
    for _,start,_,offset,n in layout['ranges']:
        image[start-0x100000:start-0x100000+n]=raw[offset:offset+n]
    require(len(image)%4096==0 and hashlib.sha256(bytes(0x100000)+image).hexdigest()==layout['memory_sha256'])
    report=bootstrap(image,meta['rip'])
    (out/'payload.bin').write_bytes(image)
    (out/'kernel.json').write_text(json.dumps(dict(meta=meta,layout=layout,bootstrap=report),indent=2))
    return layout['entry'],image

def build():
    entry,image=kernel()
    dis=sp.check_output(['llvm-objdump','-d','--disassemble-symbols=_vstart,_blade_checkpoint',
                         out/'kernel'],text=True)
    (out/'checkpoint.dis').write_text(dis)
    first=dis.split('<_vstart>:',1)[1].split('callq',1)
    require('<_blade_checkpoint>' in first[1].splitlines()[0])
    marker=dis.split('<_blade_checkpoint>:',1)[1]
    require('<_BootPML4>' in marker and 'hlt' in marker and 'retq' not in marker)
    require('callq' not in marker)
    require(all(x not in first[0]+marker for x in ('xmm','ymm','zmm','%gs:')))
    cc=['clang','--target=x86_64-pc-windows-msvc','-c']
    run(*cc,'efi/transition.S','-o',out/'transition.obj')
    raw=(out/'transition.obj').read_bytes()
    n,p,reloc=struct.unpack_from('<III',raw,36)
    require(not reloc and raw[20:28]==b'.text\0\0\0')
    stub=raw[p:p+n]
    validate(stub)
    run(*cc,'entry/embed.S','-o',out/'embed.obj')
    run(*cc,'-Isrc/xnu/pexpert',f'-DPAYLOAD_BYTES={len(image)}',f'-DPSTART={entry}',
        '-O2','-ffreestanding','-fshort-wchar','-mno-red-zone','-fno-stack-protector',
        '-Wall','-Wextra','-Werror','entry/loader.c','-o',out/'loader.obj')
    target=out/'ENTRY.EFI'
    run('lld-link','/timestamp:0','/nodefaultlib','/machine:x64','/subsystem:efi_application',
        '/entry:efi_main','/base:0x10000000','/out:'+str(target),out/'loader.obj',out/'transition.obj',out/'embed.obj')
    data=target.read_bytes()
    pe.verify(data)
    opt=struct.unpack_from('<I',data,60)[0]+24
    require(struct.unpack_from('<Q',data,opt+24)[0]==0x10000000)
    require(all(struct.unpack_from('<II',data,opt+112+5*8)))
    require(data.count(image)==1 and data.count(stub)==1)
    print(target,hex(entry),len(data),hashlib.sha256(data).hexdigest())

if __name__=='__main__':
    build()

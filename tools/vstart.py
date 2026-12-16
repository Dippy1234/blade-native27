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
research=b/'iig-research'

def run(*args):
    sp.run(args,check=True)

def kernel(out,idt,platform,tables,maps,switch,cpu,clock):
    out.mkdir(exist_ok=True)
    src=Path('src/xnu/osfmk/i386/i386_init.c')
    orig=src.read_text()
    needle='vstart(vm_offset_t boot_args_start)\n{\n'
    require(orig.count(needle)==1)
    modified=orig.replace(needle,needle+'''\tstruct boot_args;
\textern void blade_checkpoint(const struct boot_args *);
\tblade_checkpoint((const struct boot_args *)boot_args_start);
''')
    if idt:
        needle='\t\tpal_serial_init();'
        require(orig.count(needle)==1)
        modified=orig.replace(needle, """\t\textern void blade_checkpoint(const boot_args *, uint64_t);
\t\tblade_checkpoint(kernelBootArgs,(uint64_t)physfree);
"""+needle)
    if platform:
        before='__attribute__((noreturn))\nvoid\nvstart('
        require(orig.count(before)==1)
        headers='#include <pexpert/device_tree.h>\n#include "verify_tree.h"\n'
        modified=orig.replace(before,headers+before).replace(needle,Path('entry/platform.inc').read_text())
    if tables:
        # Stop before randomization and the privileged CR3 switch.
        check='        blade_checkpoint((const boot_args *)boot_args_start, (uint64_t)physfree);'
        require(modified.count(check)==1)
        modified=modified.replace(check,Path('entry/tables.inc').read_text().rstrip())
        stop='\tpostcode(VSTART_PHYSMAP_INIT);'
        require(modified.count(stop)==1)
        modified=modified.replace(stop,'\treturn; /* diagnostic only */\n'+stop)
        modified=modified.replace('#include "verify_tree.h"','#include "verify_tree.h"\n#include "initial_tables.h"')
    table_flags=['-DBLADE_TABLES','-mno-sse','-mno-sse2','-mno-mmx'] if tables else []
    if maps:
        table_flags.append('-DBLADE_MAPS')
        anchor='        blade_checkpoint((const boot_args *)boot_args_start, base_free);'
        require(modified.count(anchor)==1)
        modified=modified.replace(anchor,Path('entry/maps.inc').read_text()+anchor)
        modified=modified.replace('#include "initial_tables.h"','#include "initial_tables.h"\n#include "maps.h"')
    if switch:
        table_flags.append('-DBLADE_SWITCH')
        modified=modified.replace(anchor,Path('entry/switch.inc').read_text().rstrip())
    if cpu:
        table_flags.append('-DBLADE_CPU')
        modified=modified.replace(before,Path('entry/cpu.inc').read_text()+'\n'+before)
    if clock:
        table_flags.append('-DBLADE_CLOCK')
        modified=modified.replace(before,Path('entry/clock.inc').read_text()+'\n'+before)
        checkpoint='\tkernel_debug_string_early("i386_init");'
        require(modified.count(checkpoint)==1)
        modified=modified.replace(checkpoint,Path('entry/clock_check.inc').read_text()+checkpoint)
    local=out/src.name
    local.write_text(modified)
    (out/'checkpoint.patch').write_text(''.join(difflib.unified_diff(
        orig.splitlines(True),modified.splitlines(True),fromfile=str(src),tofile=str(local))))
    opts=json.loads((b/'entry/flags.json').read_text())
    require(opts[:3]==['clang','-target','x86_64-apple-macos26'])
    obj=out/'i386_init.o'
    run(*opts,*table_flags,'-include','meta_features.h','-std=gnu17','-I'+str(src.parent),
        '-Ientry','-fno-stack-protector','-c',local,'-o',obj)
    archive=out/'intel.a'
    shutil.copyfile(b/'blade-cpu/intel.a',archive)
    run('llvm-ar','rcsD',archive,obj)
    require(sp.check_output(['llvm-ar','p',archive,obj.name])==obj.read_bytes())
    marker=out/'marker.o'
    run(*opts[:3],*table_flags,*(['-DBLADE_PLATFORM'] if platform else []),*(['-DBLADE_IDT'] if idt else []),'-fno-stack-protector','-ffreestanding','-mno-red-zone','-mno-sse',
        '-mno-sse2','-mno-mmx','-mkernel','-O2','-Isrc/xnu/pexpert','-c','entry/switch.c' if switch else 'entry/marker.c','-o',marker)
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
    if maps:
        from interrupt_layout import audit
        report['interrupts']=audit(out,image)
    if cpu:
        import boot_cpu
        from map_rehearsal import hib_layout
        report['boot_cpu']=boot_cpu.check(image,boot_cpu.symbols(path),hib_layout(path))
    (out/'payload.bin').write_bytes(image)
    (out/'kernel.json').write_text(json.dumps(dict(meta=meta,layout=layout,bootstrap=report),indent=2))
    return layout['entry'],image

def build(idt=False,platform=False,tables=False,maps=False,switch=False,cpu=False,clock=False):
    cpu=cpu or clock
    switch=switch or cpu
    maps=maps or switch
    tables=tables or maps
    platform=platform or tables
    idt=idt or platform
    out=b/('clock-entry' if clock else 'cpu-entry' if cpu else 'switch-entry' if switch else 'maps-entry' if maps else 'tables-entry' if tables else 'platform-entry' if platform else 'idt' if idt else 'vstart')
    entry,image=kernel(out,idt,platform,tables,maps,switch,cpu,clock)
    def instructions(symbol):
        result=sp.check_output(['llvm-objdump','-d','--disassemble-symbols='+symbol,
                                out/'kernel'],text=True)
        return result.split('<'+symbol+'>:',1)[1]
    start=instructions('_vstart')
    marker=instructions('_blade_checkpoint')
    if clock:
        entry_path=instructions('_blade_enter_clock')
        wrapper=instructions('_x86_init_wrapper')
        init=instructions('_i386_init')
        require('<_i386_init>' in entry_path and '<_x86_init_wrapper>' in entry_path)
        require(wrapper.index('%rsp')<wrapper.index('callq'))
        sequence=['<_pal_i386_init>','<_tsc_init>','<_rtclock_early_init>','<_mach_absolute_time>','<_blade_clock_banner>']
        require([init.index(k) for k in sequence]==sorted(init.index(k) for k in sequence))
        require('hlt' in init and '<_kernel_startup_bootstrap>' not in init)
        detail=entry_path+wrapper+init+instructions('_tsc_init')+instructions('_rtclock_early_init')
        require(not any(x in detail for x in ('xmm','ymm','zmm')))
        (out/'clock.dis').write_text(detail)
        require('<_blade_enter_clock>' in marker)
        marker+=instructions('_blade_clock_banner')
    prefix=start.split('<_blade_checkpoint>',1)
    require(len(prefix)==2 and 'callq' in prefix[0].splitlines()[-1])
    early=prefix[0]
    fix=''
    if idt:
        fix=instructions('_fix_desc64')
        require('callq' not in fix and 'retq' in fix)
        # The AP path may precede or follow the BSP path depending on optimization.
        jump=early.split('testq\t%rdi, %rdi',1)[1].splitlines()[1].split('\t')
        require(jump[1] in ('jne','je') and jump[2].startswith('0x'))
        label=jump[2].split()[0][2:]+':'
        if jump[1]=='jne':
            require(early.count(label)==1)
            early=early[:early.index('jne')]+early[early.index(label):]
        elif label in early:
            # Clang placed the non-returning AP block between BSP blocks.
            before,ap=early.split(label)
            slave,after=ap.split('<_x86_init_wrapper>\n')
            require('<_lapic_init_slave>' in slave and '%cr3' in slave)
            require('0x'+after.split(':',1)[0] in before)
            early=before+after
        else:require(label in start)
        require(early.index('<_fix_desc64>')<early.index('lidt')<early.index('wrmsr')
                <early.index('<_physfree>') and early.count('callq')>=2)
        if platform:
            require(early.index('<_PE_init_platform>')<early.index('<_SecureDTLookupEntry>')<
                    early.index('<_SecureDTGetProperty>'))
            require('<_pal_serial_init>' not in early and '<_Idle_PTs_init>' not in early)
            if tables:
                require(early.count('<_bzero>')>=4)
                require(early.count('<_early_random>')==int(maps))
                require('<_IdlePML4>' in early and '%cr3' not in early)
            paths=['PE_init_platform','pe_init_debug','pe_identify_machine','PE_parse_boot_argn',
                   'PE_parse_boot_argn_internal','PE_boot_args','PE_i_can_has_debugger','csr_check',
                   'SecureDTInit','SecureDTLookupEntry','SecureDTGetProperty','SecureDTGetPropertyInternal',
                   'skipProperties','skipTree','strlcpy','strncmp','strcmp','strlen','ml_static_ptovirt','memcpy']
            if tables:paths.append('bzero')
            if maps:
                require(early.index('<_early_random>')<early.index('<_blade_seed_cleared>')<
                        early.index('<_physmap_init>')<early.index('<_doublemap_init>'))
                if switch:
                    require('<_master_idt64>' in early or '<_idt64_remap>' in early)
                    require(marker.count('%cr3')==3 and marker.index('lgdt')<marker.rindex('%cr3')<marker.index('mfence'))
                    require('<_IdlePML4>' in marker and marker.count('sidt')==2)
                else:require('<_idt64_remap>' not in early)
                paths.extend(['blade_seed_cleared','physmap_init','getsegbynamefromheader',
                              'getsectbynamefromheader','cpuid_leaf7_features','cpuid_features',
                              'cpuid_set_info','ccdrbg_init','cchmac','cc_clear'])
                paths.extend(['early_random_init','PE_get_random_seed','read_erandom_generate',
                              'ccdrbg_factory_nisthmac','ml_get_timebase','doublemap_init'])
            platform_dis=sp.check_output(['llvm-objdump','-d','--disassemble-symbols='+','.join(
                '_'+s for s in paths),out/'kernel'],text=True)
            require(all('<_'+s+'>:' in platform_dis for s in paths))
            require('<_SecureDTInit>' in platform_dis.split('<_PE_init_platform>:',1)[1].split('\n\n')[0])
            (out/'pe.dis').write_text(platform_dis)
            early+=platform_dis
        else:require(early.count('callq')==2)
        require('sidt' in marker and '<_vstart_trap_handler>' in marker)
        symbols={}
        for line in sp.check_output(['llvm-nm',out/'kernel'],text=True).splitlines():
            fields=line.split()
            if len(fields)==3 and fields[2] in ('_master_boot_idt64','_vstart_trap_handler'):
                symbols[fields[2]]=int(fields[0],16)
        offset=symbols['_master_boot_idt64']-0xffffff8000100000
        gate=struct.pack('<QHBBI',symbols['_vstart_trap_handler'],8,0,0x8e,0)
        require(0<=offset<0x100000 and image[offset:offset+512]==gate*32)
    else:
        require(early.count('callq')==1)
    (out/'checkpoint.dis').write_text('_vstart:'+start+'\n_fix_desc64:'+fix+'\n_blade_checkpoint:'+marker)
    require('<_BootPML4>' in marker and 'hlt' in marker and 'retq' not in marker)
    if cpu:
        require(marker.count('callq')==1+int(clock) and marker.rindex('%cr3')<marker.index('<_blade_cpu_ready>')<marker.index('mfence'))
        setup=instructions('_blade_cpu_ready')
        order=['<_cpu_data_alloc>','<_cpu_desc_init>','<_cpu_desc_load>','sgdt','sidt','sldt','strw','<_cpu_syscall_init>']
        positions=[setup.index(k) for k in order]
        require(positions==sorted(positions) and setup.count('rdmsr')>=9)
        require('%gs:' not in setup[:positions[2]])
        load=instructions('_cpu_desc_load')
        require(load.index('wrmsr')<load.index('%gs:')<load.index('lgdt')<load.index('lidt')<load.index('lldt')<load.index('ltr'))
        syscalls=instructions('_cpu_syscall_init')
        require(syscalls.count('wrmsr')==7)
        counter=instructions('_cpc_early_init')
        require(setup.index('<_cpc_early_init>')<positions[0])
        require('%gs:' not in counter)
        audit=setup+load+syscalls+instructions('_cpu_desc_init')+instructions('_cpu_data_alloc')+counter
        require(all(x not in audit for x in ('xmm','ymm','zmm')))
        (out/'cpu.dis').write_text(audit)
    else:require('callq' not in marker)
    require(all(x not in early+fix+marker for x in ('xmm','ymm','zmm','%gs:')))
    cc=['clang','--target=x86_64-pc-windows-msvc','-c']
    run(*cc,'efi/transition.S','-o',out/'transition.obj')
    raw=(out/'transition.obj').read_bytes()
    n,p,reloc=struct.unpack_from('<III',raw,36)
    require(not reloc and raw[20:28]==b'.text\0\0\0')
    stub=raw[p:p+n]
    validate(stub)
    run(*cc,f'-DPAYLOAD_PATH="{out}/payload.bin"','entry/embed.S','-o',out/'embed.obj')
    run(*cc,*(['-DBLADE_CLOCK'] if clock else []),*(['-DBLADE_SWITCH'] if switch else []),*(['-DBLADE_MAPS'] if maps else []),*(['-DBLADE_TABLES'] if tables else []),*(['-DBLADE_PLATFORM'] if platform else []),'-Isrc/xnu/pexpert',f'-DPAYLOAD_BYTES={len(image)}',f'-DPSTART={entry}',
        '-O2','-ffreestanding','-fshort-wchar','-mno-red-zone','-fno-stack-protector',
        '-Wall','-Wextra','-Werror','entry/loader.c','-o',out/'loader.obj')
    target=out/('CLOCK.EFI' if clock else 'CPU.EFI' if cpu else 'SWITCH.EFI' if switch else 'MAPS.EFI' if maps else 'TABLES.EFI' if tables else 'PLATFORM.EFI' if platform else 'IDT.EFI' if idt else 'ENTRY.EFI')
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
    build(idt=True)
    build(platform=True)
    build(tables=True)
    build(maps=True)
    build(switch=True)
    build(cpu=True)
    build(clock=True)

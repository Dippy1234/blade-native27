"""Run XNU mapping arithmetic on scratch buffers, stopping before CPU updates."""
from pathlib import Path
import json,re,struct,subprocess
from inspect_macho import parse,require
import initial_tables

def hib_layout(path):
    raw=path.read_bytes()
    meta=parse(lambda offset,n:raw[offset:offset+n],len(raw))
    require(meta['arch']=='x86_64' and meta['filetype']==2 and meta['names'].count('__HIB')==1)
    pos=32
    for _ in range(struct.unpack_from('<I',raw,16)[0]):
        tag,n=struct.unpack_from('<II',raw,pos)
        if tag==25 and raw[pos+8:pos+24].rstrip(b'\0')==b'__HIB':
            hib=raw[pos:pos+n]
            break
        pos+=n
    addr,size=struct.unpack_from('<QQ',hib,24)
    require(addr==0xffffff8000100000 and 0<size<=0x100000)
    count=struct.unpack_from('<I',hib,64)[0]
    require(len(hib)==72+80*count)
    txt,=[struct.unpack_from('<QQ',hib,i+32) for i in range(72,len(hib),80)
          if hib[i:i+16].rstrip(b'\0')==b'__text']
    require(addr<=txt[0]<=meta['rip']<sum(txt)<=addr+size and not txt[0]%4096)
    return dict(HIB_ADDR=addr,HIB_SIZE=size,TEXT_ADDR=txt[0],TEXT_SIZE=txt[1])

def check(cpu=False):
    report=initial_tables.check()
    out=Path('build/initial-tables')
    src=Path('src/xnu/osfmk/i386')
    pmap=(src/'pmap.h').read_text()
    code=(src/'i386_init.c').read_text()
    constants=[]
    for key in '''PML4SHIFT PDPTSHIFT PDESHIFT PTESHIFT NPDPTPG NBPDPT PDPTMASK NPDPG PDSHIFT NBPD
               KERNEL_KEXTS_INDEX KERNEL_PHYSMAP_PML4_COUNT_MAX KERNEL_KASAN_PML4_FIRST
               KERNEL_DBLMAP_PML4_INDEX INTEL_PTE_NX INTEL_PTE_REF INTEL_PTE_PS PTE_PER_PAGE'''.split():
        line,=re.findall(r'^#define\s+'+key+r'[ \t]+.*$',pmap,re.M)
        constants.append(line)
    constants.append(pmap[pmap.index('#define KVADDR('):pmap.index('\n\n',pmap.index('#define KVADDR('))])
    phys=code[code.index('static int\nphysmap_init_L2('):code.index('void doublemap_init(uint8_t);')]
    double=code[code.index('void\ndoublemap_init(uint8_t randL3)'):code.index('idt64_hndl_table0[1] = DBLMAP')]+ '}\n'
    require('set_cr3' not in phys+double and 'dblmap_dist =' in double)
    linked=Path('build/cpu-entry' if cpu else 'build/switch-entry')
    meta=json.loads((linked/'kernel.json').read_text())
    require(meta['layout']['simulated_bytes']+278528==report['start'])
    layout=hib_layout(linked/'kernel')
    names={'_window','_master_boot_idt64','_low_intstack','_low_eintstack','_blade_checkpoint',
           '_vstart_trap_handler','_master_idt64'}
    if cpu:
        names.update(('_blade_cpu_ready','_master_ldt','_master_gdt','_master_ktss64','_master_sstk',
                      '_hi64_sysenter','_hi64_syscall','_scdatas','_cpshadows','_cpu_data_ptr','_cpu_data_master'))
    symbols={}
    for line in subprocess.check_output(['llvm-nm',linked/'kernel'],text=True).splitlines():
        fields=line.split()
        if len(fields)==3 and fields[2] in names:
            symbols[fields[2]]=int(fields[0],16)
    require(set(symbols)==names)
    window=symbols['_window']-0xffffff8000000000
    require(0x200000<=window<=meta['layout']['simulated_bytes']-12288 and not window%4096)
    image=(linked/'payload.bin').read_bytes()
    require(not any(image[window-0x100000:window-0x100000+12288]))
    vectors=symbols['_master_idt64']-layout['HIB_ADDR']
    traps=[struct.unpack_from('<Q',image,vectors+16*i)[0] for i in range(256)]
    constants.append('static const uint64_t traps[256]={'+','.join(hex(t)+'ULL' for t in traps)+'};')
    constants.append(f'#define WINDOW_PA {window}ULL')
    addresses=list(symbols.values())+[layout['HIB_ADDR'],symbols['_low_eintstack']-1,
                0xffffff8000000000+meta['layout']['simulated_bytes']+8192]
    if cpu:
        aliases=[symbols[k] for k in ('_master_ldt','_master_gdt','_master_ktss64','_master_sstk',
                                      '_hi64_sysenter','_hi64_syscall','_cpshadows','_master_idt64')]
        aliases.append(symbols['_master_sstk']+512)
        constants.append('static const uint64_t cpu_aliases[]={'+','.join(hex(t)+'ULL' for t in aliases)+'};')
        constants.append('#define CPU_ALIASES 1')
    constants.append('static const uint64_t live[]={'+','.join(hex(t)+'ULL' for t in addresses)+'};')
    constants.extend(f'#define {key} {val:#x}ULL' for key,val in layout.items())
    (out/'pinned_maps.h').write_text(code[:code.index('*/')+2]+'\n'+'\n'.join(constants)+'\n'+phys+double)
    subprocess.run(['clang','-O2','-Wall','-Werror','-I'+str(out),'-DPROBE_END='+str(report['start']),
                    'tests/map_rehearsal.c','-o',out/'maps'],check=True)
    subprocess.run([out/'maps'],check=True)
    report.update(layout,vector_aliases=len(traps),window_physical=window,framebuffer_test_base=0x4000000ffc,framebuffer_slot=492,
                  model_ram_gib=64,physmap_gib=68,offset_cases=256,extra_pages=72,
                  end_after_maps=report['end']+72*4096,remapped_idt=False)
    if cpu:report['cpu_aliases']=len(aliases)
    (out/('cpu-maps.json' if cpu else 'maps.json')).write_text(json.dumps(report,indent=2))
    return report

if __name__=='__main__':print(check())

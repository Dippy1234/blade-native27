"""Check the CPU probe's linked boot structures without executing kernel code."""
from pathlib import Path
import re,struct,subprocess
from inspect_macho import require
from map_rehearsal import hib_layout

def symbols(kernel):
    names=set('scdatas cpu_data_ptr cpu_data_master real_ncpus cpshadows low_eintstack master_gdt master_idt64 master_ldt master_ktss64 master_sstk hi64_syscall hi64_sysenter kernel_ldt_desc64 kernel_tss_desc64'.split())
    result={}
    for line in subprocess.check_output(['llvm-nm',kernel],text=True).splitlines():
        parts=line.split()
        if len(parts)==3 and parts[2][1:] in names and parts[2].startswith('_'):
            key=parts[2][1:]
            require(key not in result)
            result[key]=int(parts[0],16)
    require(result.keys()==names)
    return result

def check(image,sym,layout):
    base=layout['HIB_ADDR']
    text=layout['TEXT_ADDR']
    def read(key,offset=0,fmt='Q'):
        pos=sym[key]+offset-base
        require(0<=pos<=len(image)-struct.calcsize('<'+fmt))
        return struct.unpack_from('<'+fmt,image,pos)[0]
    offsets=dict(re.findall(r'^#define (CPU_THIS|CPU_NUMBER_GS|CPU_INT_STACK_TOP|CPU_DSHADOW) (\d+)$',
                            Path('build/entry/assym.s').read_text(),re.M))
    for field,target in [('CPU_THIS','scdatas'),('CPU_INT_STACK_TOP','low_eintstack'),('CPU_DSHADOW','cpshadows')]:
        require(read('scdatas',int(offsets[field]))==sym[target])
    require(read('scdatas',int(offsets['CPU_NUMBER_GS']),'I')==0 and read('real_ncpus',0,'I')==1)
    require(read('cpu_data_ptr')==read('cpu_data_master')==sym['scdatas'])
    for name,n in [('master_gdt',152),('master_idt64',4096),('master_ldt',24),
                   ('master_ktss64',104),('master_sstk',520),('cpshadows',8)]:
        require(base<=sym[name]<=text-n and sym[name]%16==0)
    for key in ('hi64_syscall','hi64_sysenter'):
        require(text<=sym[key]<text+layout['TEXT_SIZE'])
    require(sym['hi64_syscall']!=sym['hi64_sysenter'])
    for i,access in enumerate([0,0x9a,0x92,0xfa,0xf2,0xfa]):
        require(read('master_gdt',8*i+5,'B')==access)
    require(read('kernel_ldt_desc64',8)==0x82000017 and read('kernel_tss_desc64',8)==0x89000067)
    return dict(cpu=0,stack=sym['low_eintstack'],sysenter=sym['hi64_sysenter'],syscall=sym['hi64_syscall'])

def harness(out):
    src=Path('src/xnu/osfmk/i386')
    seg=(src/'seg.h').read_text()
    mp=(src/'mp_desc.c').read_text()
    tss=(src/'tss.h').read_text()
    layout=hib_layout(out/'kernel')
    sym=symbols(out/'kernel')
    image=(out/'payload.bin').read_bytes()
    check(image,sym,layout)
    declarations=[]
    for name in ('ACC_TYPE','ACC_CALL_GATE','ACC_INTR_GATE','ACC_TRAP_GATE'):
        line,=re.findall(r'^#define '+name+r'[ \t]+.*$',seg,re.M)
        declarations.append(line)
    for name,source in [('real_descriptor64',seg),('real_gate64',seg),('fake_descriptor64',seg),('sysenter_stack',tss)]:
        start=source.index('struct '+name+' {')
        declarations.append(source[start:source.index('};',start)+2])
    declarations.append(mp[mp.index('void\nfix_desc64('):mp.index('extern unsigned mldtsz;')])
    for name in ('master_idt64','kernel_ldt_desc64','kernel_tss_desc64','master_ldt','master_ktss64','master_sstk'):
        declarations.append(f"#define {name.upper()} {sym[name]-layout['HIB_ADDR']}ULL")
    notices=[s[:s.index('*/')+2] for s in (seg,tss,mp)]
    (out/'cpu_types.h').write_text('\n'.join(notices+declarations)+'\n')
    subprocess.run(['clang','-O2','-Wall','-Werror','-I'+str(out),'tests/boot_cpu.c','-o',out/'mock-cpu'],check=True)
    subprocess.run([out/'mock-cpu',out/'payload.bin'],check=True)

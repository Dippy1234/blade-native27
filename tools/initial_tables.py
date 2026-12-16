"""Exercise only the first four allocations of Apple's Idle_PTs_init in host memory."""
import json,re,subprocess
from pathlib import Path
from inspect_macho import require

def check():
    out=Path('build/initial-tables')
    out.mkdir(exist_ok=True)
    src=Path('src/xnu/osfmk/i386')
    pmap=(src/'pmap.h').read_text()
    code=(src/'i386_init.c').read_text()
    constants=[]
    for key in ('NKPT','NPGPTD','KERNEL_PML4_INDEX'):
        line,=re.findall(r'^#define\s+'+key+r'[ \t]+.*$',pmap,re.M)
        constants.append(line)
    fill=code[code.index('static void\nfillkpt('):code.index('extern pmap_paddr_t first_avail;')]
    body=code[code.index('KPTphys  = ALLOCPAGES'):code.index('postcode(VSTART_PHYSMAP_INIT);')]
    require(body.count('ALLOCPAGES(')==4 and body.count('fillkpt(')==4)
    (out/'pinned_tables.h').write_text(code[:code.index('*/')+2]+'\n'+'\n'.join(constants)+
        '\n'+fill+'static void build_tables(void){\n'+body+'}\n')
    layout=json.loads(Path('build/tables-entry/kernel.json').read_text())['layout']
    start=layout['simulated_bytes']+8192+4096+256*1024+4096
    subprocess.run(['clang','-Wall','-Werror','-O2','-I'+str(out),'-DPROBE_END='+str(start),
                    'tests/initial_tables.c','-o',out/'mock'],check=True)
    subprocess.run([out/'mock'],check=True)
    report=dict(start=start,end=start+506*4096,pages=506,cr3_loaded=False,hardware=False)
    (out/'report.json').write_text(json.dumps(report,indent=2))
    return report

if __name__=='__main__':print(check())

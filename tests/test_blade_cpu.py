"""Run the actual XNU family dispatch in isolation, without privileged instructions."""
import re,subprocess,unittest
from pathlib import Path

class BladeCpu(unittest.TestCase):
    def test_acpi(self):
        subprocess.run(["clang","-Wall","-Werror","-fshort-wchar","tests/acpi.c","-o","build/test-acpi"],check=True)
        subprocess.run(["build/test-acpi"],check=True)
    def test_family(self):
        src=Path('src/xnu/osfmk')
        build=Path('build/blade-cpu')
        def dispatch(p):
            text=p.read_text()
            start=text.index('static uint32_t\ncpuid_set_cpufamily(')
            return text[start:text.index('\n}',start)+2]
        old=dispatch(src/'i386/cpuid.c')
        new=dispatch(build/'cpuid.c')
        macros='\n'.join(line for path in (src/'i386/cpuid.h',src/'mach/machine.h')
                         for line in path.read_text().splitlines()
                         if re.match(r'#define\s+(CPUID_MODEL_|CPUFAMILY_(INTEL_|UNKNOWN))',line))
        body='''#include <stdint.h>
#include <assert.h>
#define DBG(...)
typedef struct {
    uint32_t cpuid_family,cpuid_model,cpuid_cpufamily;
    struct {uint32_t numerator,denominator;} cpuid_tsc_leaf;
} i386_cpu_info_t;
'''+macros+'\n'+old.replace('cpuid_set_cpufamily','stock')+'\n'+new+'''
int main(void){
    i386_cpu_info_t cpu={6,0,0,{120,2}};
    for(unsigned i=0;i<256;i++){
        cpu.cpuid_model=i;
        unsigned before=stock(&cpu),after=cpuid_set_cpufamily(&cpu);
        if(i==0x8d)assert(before==CPUFAMILY_UNKNOWN&&after==CPUFAMILY_INTEL_ICELAKE);
        else assert(after==before);
        assert(cpu.cpuid_model==i);
    }
    cpu.cpuid_model=0x8d;
    cpu.cpuid_family=15;assert(!cpuid_set_cpufamily(&cpu));
    cpu.cpuid_family=6;cpu.cpuid_tsc_leaf.numerator=0;assert(!cpuid_set_cpufamily(&cpu));
    cpu.cpuid_tsc_leaf.numerator=120;cpu.cpuid_tsc_leaf.denominator=1;assert(!cpuid_set_cpufamily(&cpu));
}
'''
        subprocess.run(['clang','-Wall','-Werror','-x','c','-','-o',build/'dispatch'],input=body,text=True,check=True)
        subprocess.run([build/'dispatch'],check=True)
    def test_archive_linked(self):
        link=Path('build/iig-research/kernel.map').read_bytes()
        self.assertIn(b'/blade-cpu/intel.a(cpuid.o)',link)
        self.assertNotIn(b'/entry/intel.a(cpuid.o)',link)

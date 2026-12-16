#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <strings.h>
#include <stddef.h>
#include "cpu_types.h"
_Static_assert(sizeof(struct fake_descriptor64)==16,"Intel descriptor size");
static void read_entries(FILE *f,long offset,struct fake_descriptor64 *entries,unsigned count){
    assert(!fseek(f,offset,SEEK_SET));
    assert(fread(entries,16,count,f)==count);
}
static void system_descriptor(struct fake_descriptor64 desc,uint64_t address,unsigned access,unsigned limit){
    desc.offset64=address;
    fix_desc64(&desc,1);
    struct real_descriptor64 d;
    __builtin_memcpy(&d,&desc,16);
    uint64_t actual=d.base_low16 | ((uint64_t)d.base_med8<<16) |
                    ((uint64_t)d.base_high8<<24) | ((uint64_t)d.base_top32<<32);
    assert(actual==address && d.access8==access && d.limit_low16==limit);
    assert(!d.limit_high4 && !d.granularity4 && !d.reserved32);
}
int main(int argc,char **argv){
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");
    assert(f);
    struct fake_descriptor64 original[256],gates[256],ldt,tss;
    read_entries(f,MASTER_IDT64,original,256);
    read_entries(f,KERNEL_LDT_DESC64,&ldt,1);
    read_entries(f,KERNEL_TSS_DESC64,&tss,1);
    fclose(f);
    for(unsigned slide=0;slide<256;slide++){
        uint64_t base=0xffff000000000000ULL|(493ULL<<39)|((uint64_t)slide<<30);
        uint64_t distance=base-0xffffff8000100000ULL;
        system_descriptor(ldt,base+MASTER_LDT,0x82,23);
        system_descriptor(tss,base+MASTER_KTSS64,0x89,103);
        assert(!((base+MASTER_SSTK+offsetof(struct sysenter_stack,top))&15));
        for(unsigned i=0;i<256;i++){
            gates[i]=original[i];
            gates[i].offset64+=distance;
        }
        fix_desc64(gates,256);
        for(unsigned i=0;i<256;i++){
            struct real_gate64 gate;
            __builtin_memcpy(&gate,&gates[i],16);
            uint64_t pc=gate.offset_low16|((uint64_t)gate.offset_high16<<16)|((uint64_t)gate.offset_top32<<32);
            assert(pc==original[i].offset64+distance && gate.selector16==8);
            assert(gate.IST==original[i].size_or_IST && gate.access8==original[i].access);
            assert(!gate.zeroes5 && !gate.reserved32);
        }
    }
}

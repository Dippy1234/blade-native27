#include <stdlib.h>
#define RESERVE (32U<<20)
#define MAP_TEST
#include "initial_tables.c"
typedef uintptr_t vm_offset_t;
typedef uint64_t pd_entry_t,pdpt_entry_t;
typedef struct {uint64_t vmaddr,vmsize;} Segment;
typedef struct {uint64_t addr,size;} kernel_section_t;
static Segment hib,*hdescseg;
static kernel_section_t text;
#define getsegbynamefromheader(h,name) (&hib)
#define getsectbynamefromheader(h,seg,name) (&text)
#define round_page_64(n) (((n)+4095)&~4095ULL)
#define GB (1ULL<<30)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define DBG(...) ((void)0)
#define panic(...) abort()
#define kprintf(...) abort()
static struct {uint64_t PhysicalMemorySize;} args,*kernelBootArgs=&args;
static int kernPhysPML4Index,kernPhysPML4EntryCount;
static uint64_t *dblmapL3,dblmap_base,dblmap_max,dblmap_dist;
static unsigned dblallocs;
#include "pinned_maps.h"
#include "../entry/idle_window.h"
#include "../entry/maps.h"
static _Alignas(4096) uint64_t fb_tables[3*512];
// Independent walk of the 4 KiB mappings visible after the proposed switch.
static uint64_t translate(uint64_t va){
    const uint64_t *table=IdlePML4;
    for(int shift=39;shift>=12;shift-=9){
        uint64_t e=table[(va>>shift)&511];
        if(!(e&1))return UINT64_MAX;
        uint64_t pa=e&0x000ffffffffff000ULL;
        if(shift==12)return pa+(va&4095);
        assert(!(e&128));
        if(pa>=WINDOW_PA && pa<WINDOW_PA+12288)
            table=fb_tables+(pa-WINDOW_PA)/8;
        else {
            assert(pa>=start && pa+4096<=physfree);
            table=(const uint64_t*)(backing+(pa-start));
        }
    }
    abort();
}
static void display(uint64_t direct_end){
    uint64_t old[512];
    memcpy(old,IdlePML4,sizeof(old));
    memset(fb_tables,0,sizeof(fb_tables));
    const uint64_t addr=0x4000000ffcULL,pa=WINDOW_PA,flags=INTEL_PTE_NX|3;
    assert(!idle_window(direct_end-4096,8192,direct_end,IdlePML4,fb_tables,pa,start));
    assert(!idle_window(addr,8192,direct_end,IdlePML4,fb_tables,start-4096,start));
    assert(!idle_window(addr,32772,direct_end,IdlePML4,fb_tables,pa,start));
    fb_tables[1535]=1;
    assert(!idle_window(addr,8192,direct_end,IdlePML4,fb_tables,pa,start));
    fb_tables[1535]=0;
    assert(!memcmp(old,IdlePML4,sizeof(old)));
    uint64_t va=idle_window(addr,32768,direct_end,IdlePML4,fb_tables,pa,start);
    assert(va==KVADDR(492,0,0,0)+4092);
    assert(IdlePML4[492]==(flags|pa));
    assert(translate(va)==addr && translate(va+40*32768-1)==addr+40*32768-1);
    assert(translate(va+40*32768+4)==UINT64_MAX);
    for(unsigned i=0;i<sizeof(live)/sizeof(*live);i++){
        assert(translate(live[i])==(live[i]&0xffffffff));
        assert(translate(live[i]&0xffffffff)==UINT64_MAX);
    }
    for(unsigned i=0;i<256;i++)
        assert(translate(traps[i]+dblmap_dist)==(traps[i]&0xffffffff));
    assert(fb_tables[0]==(flags|(pa+4096)) && fb_tables[512]==(flags|(pa+8192)));
    for(unsigned i=0;i<512;i++){
        if(i!=492)assert(old[i]==IdlePML4[i]);
        if(i)assert(!fb_tables[i] && !fb_tables[512+i]);
        uint64_t pte=i<321 ? INTEL_PTE_NX|(0x4000000000ULL+i*4096)|0x1b : 0;
        assert(fb_tables[1024+i]==pte);
    }
#ifdef CPU_ALIASES
    for(unsigned i=0;i<sizeof(cpu_aliases)/sizeof(*cpu_aliases);i++)
        assert(translate(cpu_aliases[i]+dblmap_dist)==(cpu_aliases[i]&0xffffffff));
#endif
    assert(!idle_window(addr,8192,direct_end,IdlePML4,fb_tables,pa,start));
}

// Translate only pointers into the simulated reservation. HIB addresses in
// Apple's doublemap_init use the low 32 bits of the high kernel alias.
static uint64_t *next_table(uint64_t entry,uint64_t flags){
    uint64_t addr=entry&~flags;
    assert((entry&flags)==flags && !(addr&4095) && addr>=start && addr<physfree);
    return (uint64_t*)(backing+addr-start);
}
static void run(unsigned ram,unsigned slide){
    start=physfree=PROBE_END;
    dblallocs=0;
    args.PhysicalMemorySize=ram*GB;
    hib=(Segment){HIB_ADDR,HIB_SIZE};
    text=(kernel_section_t){TEXT_ADDR,TEXT_SIZE};
    build_tables();
    uint64_t low,high;
    physmap_init(slide,&low,&high);
    doublemap_init(255-slide);
    unsigned l4=(ram+4+slide+511)/512;
    assert(kernPhysPML4Index==510-l4 && kernPhysPML4EntryCount==l4);
    assert(high-low==(ram+4)*GB && low==KVADDR(510-l4,slide,0,0));
    assert(dblallocs==3 && dblmap_max-dblmap_base==round_page_64(HIB_SIZE));
    assert(physfree==start+BLADE_PT_BYTES+4096ULL*(ram+4+l4+3));
    assert(dblmap_base==HIB_ADDR+dblmap_dist);
    for(unsigned i=0;i<ram+4;i++){
        unsigned j=slide+i;
        uint64_t flags=INTEL_PTE_NX|3;
        uint64_t *l3=next_table(IdlePML4[510-l4+j/512],flags);
        uint64_t *l2=next_table(l3[j%512],flags);
        for(unsigned k=0;k<512;k++)
            assert(l2[k]==((i*GB+k*NBPD)|flags|INTEL_PTE_PS));
    }
    uint64_t *l3=next_table(IdlePML4[493],35);
    uint64_t *l2=next_table(l3[255-slide],3);
    uint64_t *l1=next_table(l2[0],35);
    for(unsigned k=0;k<512;k++){
        uint64_t va=HIB_ADDR+4096*k;
        int exec=va>=TEXT_ADDR && va<TEXT_ADDR+round_page_64(TEXT_SIZE);
        uint64_t flags=exec?1:INTEL_PTE_NX|3;
        assert(l1[k]==(va<HIB_ADDR+HIB_SIZE?((va&0xffffffff)|flags):0));
    }
    assert(!IdlePML4[0] && !IdlePML4[510]);
    if(ram==64){
        unsigned mirror=255-slide;
        assert(blade_maps_ok(KPTphys,start,physfree,slide,mirror,HIB_SIZE,TEXT_ADDR-HIB_ADDR,TEXT_SIZE));
        if(slide==0 || slide==255){
            unsigned indexes[]={505*512+509,506*512+slide,507*512,575*512+mirror,576*512,577*512};
            for(unsigned i=0;i<sizeof(indexes)/sizeof(*indexes);i++){
                KPTphys[indexes[i]]^=INTEL_PTE_NX;
                assert(!blade_maps_ok(KPTphys,start,physfree,slide,mirror,HIB_SIZE,TEXT_ADDR-HIB_ADDR,TEXT_SIZE));
                KPTphys[indexes[i]]^=INTEL_PTE_NX;
            }
        }
        display(high-low);
    }
}
int main(void){
    for(unsigned i=0;i<256;i++)run(64,i);
    run(512,255);
    run(2048,0);
}

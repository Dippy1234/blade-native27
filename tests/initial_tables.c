#include <stdint.h>
#include <assert.h>
#include <string.h>
#include "../entry/initial_tables.h"
// Host addresses back only the separate reserved range. Physical page numbers
// are encoded relative to the simulated end of the boot payload.
typedef uint64_t pt_entry_t;
#ifndef RESERVE
#define RESERVE BLADE_PT_BYTES
#endif
static _Alignas(4096) unsigned char scratch[RESERVE+8192];
static unsigned char *const backing=scratch+4096;
static uintptr_t start;
static uintptr_t physfree;
static pt_entry_t *KPTphys,*IdlePTD,*IdlePDPT,*IdlePML4;
#define PAGE_SHIFT 12
#define PAGE_SIZE 4096
#define INTEL_PTE_VALID 1
#define INTEL_PTE_WRITE 2
#define ID_MAP_VTOP(p) ((uintptr_t)(p)>=0xffffff8000000000ULL ? ((uintptr_t)(p)&0xffffffff) : (start+((uintptr_t)(p)-(uintptr_t)backing)))
static void *ALLOCPAGES(unsigned count){
    uintptr_t offset=physfree-start;
    assert(count && count<=BLADE_PT_PAGES && offset<=RESERVE-count*4096ULL);
    memset(backing+offset,0,count*4096ULL);
    physfree+=count*4096ULL;
    return backing+offset;
}
#include "pinned_tables.h"
#ifndef MAP_TEST
static void check(uintptr_t addr){
    memset(scratch,0xaa,sizeof(scratch));
    start=physfree=addr;
    build_tables();
    assert(physfree==start+BLADE_PT_BYTES);
    assert((void*)KPTphys==backing && IdlePML4==KPTphys+505*512);
    assert(blade_tables_ok(KPTphys,start,physfree));
    assert(!blade_tables_ok(KPTphys,start+1,physfree+1));
    assert(!blade_tables_ok(KPTphys,start,physfree-4096));
    unsigned test[]={0,(physfree>>12)-1,physfree>>12,500*512,504*512,505*512,506*512-1};
    for(unsigned i=0;i<sizeof(test)/sizeof(*test);i++){
        KPTphys[test[i]]^=1;
        assert(!blade_tables_ok(KPTphys,start,physfree));
        KPTphys[test[i]]^=1;
    }
    for(unsigned i=0;i<4096;i++)assert(scratch[i]==0xaa && backing[BLADE_PT_BYTES+i]==0xaa);
}
int main(void){
    check(0x200000);
    check(PROBE_END);
    check(256ULL<<20);
}
#endif

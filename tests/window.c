#include <stdint.h>
#include <assert.h>
#include "../entry/window.h"
static uint64_t slot,pdpt[512],pd[512],pt[512];
static uint64_t window(uint64_t base,unsigned row){
    return framebuffer_window(base,row,&slot,pdpt,pd,pt,0x200000,0x201000,0x202000);
}
int main(void){
    // Physical Blade GOP, 40 rows at 2560 BGR pixels per row.
    uint64_t physical[512]={0},middle[512]={0},leaf[512]={0},top=0;
    assert(framebuffer_window(0x4000000000ULL,2560*4,&top,physical,middle,leaf,
                              0x10c9000,0x10ca000,0x10cb000)==(1ULL<<39));
    assert(top==0x10c9003 && physical[0]==0x10ca003 && middle[0]==0x10cb003);
    for(unsigned j=0;j<512;j++)assert(leaf[j]==(j<100?0x400000001bULL+4096*j:0));
    assert(window(0x80000000,1024)==0x80000000);
    assert(!window(0xfffff000,1024));
    assert(!window(1ULL<<46,1024));
    assert(!window(0x4000000001,4096));
    assert(!window(0x4000000000,32772));
    assert(!slot);
    assert(window(0x4000000ffc,32768)==(1ULL<<39)+4092);
    assert(slot==0x200003 && pdpt[0]==0x201003 && pd[0]==0x202003);
    for(unsigned j=0;j<512;j++){
        assert(pt[j]==(j<321 ? 0x400000001bULL+4096*j : 0));
        if(j)assert(!pdpt[j] && !pd[j]);
    }
    assert(!window(0x4100000000,4096));
    assert(pt[0]==0x400000001bULL);
}

// Host test of the handoff decisions against the Blade inventory photographed
// on 17 December (14 bus masters before, 9 after isolation) plus lspci -n.
#include <assert.h>
#include <string.h>
#include "../efi/types.h"
#include "../entry/isolate.h"

static const D blade[][3]={ // address, class, bus master before
    {0x000,0x060000,1},{0x008,0x060400,1},{0x009,0x060400,1},{0x200,0x010802,1},
    {0x010,0x030000,1},{0x038,0x060400,1},{0x03a,0x060400,1},{0x068,0x0c0330,1},
    {0x0a0,0x0c0330,1},{0x0a8,0x0c8000,1},{0x0d8,0x060400,1},{0x0da,0x060400,1},
    {0x0db,0x060400,1},{0x0f8,0x060100,1},
    {0x100,0x030200,0},{0x101,0x040300,0},{0x020,0x118000,0},{0x040,0x088000,0},
    {0x050,0x118000,0},{0x06a,0x0c0340,0},{0x06b,0x0c0340,0},{0x0a2,0x050000,0},
    {0x0b0,0x078000,0},{0x5a00,0xff0000,0},{0x5b00,0x028000,0},{0x0fb,0x040380,0},
    {0x0fc,0x0c0500,0},{0x0fd,0x0c8000,0},
};
enum { N=sizeof(blade)/sizeof(*blade) };

static void fill(IsoInventory *r,int isolated){
    memset(r,0,sizeof(*r));
    r->complete=1;
    for(D i=0;i<N;i++){
        D a=blade[i][0];
        r->address[i]=a;r->klass[i]=blade[i][1];r->id[i]=0x12345678;
        int off=isolated&&(a==0x009||a==0x200||a==0x068||a==0x0a0||a==0x0a8);
        r->command[i]=3|(blade[i][2]&&!off?4:0);  // memory+I/O decode, BM per photo
    }
    r->count=N;
}

static D *command(IsoInventory *r,D address){
    for(D i=0;i<r->count;i++)if(r->address[i]==address)return &r->command[i];
    assert(0);
    return 0;
}

int main(void){
    IsoInventory r;
    assert(N==28);
    fill(&r,0);
    assert(iso_preflight_ok(&r,0x68));
    assert(!iso_handoff_ready(&r,0x68));           // NVMe still a bus master
    assert(!iso_preflight_ok(&r,0x70));            // wrong boot USB address
    fill(&r,1);
    assert(iso_handoff_ready(&r,0x68));            // the photographed isolated state
    D bm=0;
    for(D i=0;i<r.count;i++)bm+=!!(r.command[i]&4);
    assert(bm==9);
    *command(&r,0x009)|=4;                         // NVMe root port left on
    assert(!iso_handoff_ready(&r,0x68));
    fill(&r,1);
    *command(&r,0x068)|=4;                         // boot xHCI left on
    assert(!iso_handoff_ready(&r,0x68));
    for(int isolated=0;isolated<2;isolated++){
        fill(&r,isolated);
        *command(&r,0x100)|=4;                     // RTX starts DMA
        assert(!iso_preflight_ok(&r,0x68)&&!iso_handoff_ready(&r,0x68));
        fill(&r,isolated);
        *command(&r,0x5b00)|=4;                    // Wi-Fi starts DMA
        assert(!iso_preflight_ok(&r,0x68)&&!iso_handoff_ready(&r,0x68));
    }
    fill(&r,0);
    r.klass[23]=0x010601;                          // a storage controller not covered
    assert(!iso_preflight_ok(&r,0x68));
    fill(&r,0);
    r.complete=0;
    assert(!iso_preflight_ok(&r,0x68));
    fill(&r,1);
    r.complete=0;
    assert(!iso_handoff_ready(&r,0x68));
    fill(&r,0);
    r.klass[7]=0x0c0320;                           // boot function is not an xHCI
    assert(!iso_preflight_ok(&r,0x68));
    // Started from an internal drive: no USB exempted, so a USB controller outside the list stops the start.
    fill(&r,0);
    assert(!iso_preflight_ok(&r,ISO_NO_BOOT_USB));  // 0x68 is a bus master and not a target here
    *command(&r,0x068)&=~4U;
    assert(iso_preflight_ok(&r,ISO_NO_BOOT_USB));
    *command(&r,0x5b00)|=4;                        // Wi-Fi starts DMA
    assert(!iso_preflight_ok(&r,ISO_NO_BOOT_USB));
    fill(&r,0);*command(&r,0x068)&=~4U;
    r.klass[23]=0x010601;                          // uncovered storage
    assert(!iso_preflight_ok(&r,ISO_NO_BOOT_USB));
    fill(&r,0);*command(&r,0x068)&=~4U;r.complete=0;
    assert(!iso_preflight_ok(&r,ISO_NO_BOOT_USB));
    return 0;
}

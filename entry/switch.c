// Isolated diagnostic. No firmware calls, interrupt enable or driver startup.
#include <pexpert/i386/boot.h>
#include "banner.h"
#include "idt.h"
#include "idle_window.h"
#include "maps.h"

extern uint64_t master_boot_idt64[],BootPML4[];
extern volatile uint64_t *IdlePML4;
extern void vstart_trap_handler(void);
static volatile uint64_t window[3*512] __attribute__((aligned(4096)));
#define HIGH 0xffffff8000000000ULL
#define PHYS(x) ((uint64_t)(x)-HIGH)
#define STOP() do { for (;;) __asm__ volatile("cli; hlt"); } while(0)

__attribute__((noreturn)) void blade_checkpoint(const boot_args *args,uint64_t free_start){
    uint64_t old,sp;
    struct BladeIdtr idtr,gdtr;
    __asm__ volatile("cli; mov %%cr3,%0; mov %%rsp,%1; sidt %2; sgdt %3"
                     : "=r"(old),"=r"(sp),"=m"(idtr),"=m"(gdtr) :: "memory");
    if(old!=PHYS(BootPML4) || PHYS(sp)<0x101000 || PHYS(sp)>=0x200000 ||
       gdtr.address!=0x100000 || gdtr.limit<15 || gdtr.limit>=4096 ||
       !gates_valid(&idtr,(uint64_t)master_boot_idt64,(uint64_t)vstart_trap_handler,master_boot_idt64) ||
       PHYS(args)<0x200000 || PHYS(args+1)!=args->MemoryMap ||
       args->MemoryMap+256ULL*1024+4096!=free_start ||
       args->kaddr!=0x200000 || args->kaddr+(uint64_t)args->ksize!=free_start ||
       args->PhysicalMemorySize!=BLADE_INSTALLED || args->Video.v_depth!=32 ||
       args->Video.v_width<256 || args->Video.v_height<40)STOP();
    volatile uint64_t *root=IdlePML4;
    uint64_t next=PHYS(root);
    if(next!=free_start+505*4096 || root[0] || !root[511])STOP();
    uint64_t fb=idle_window(args->Video.v_baseAddr,args->Video.v_rowBytes,BLADE_MAPPED,
                            root,window,PHYS(window),free_start);
    if(!fb)STOP();
    // XNU's bootstrap GDTR still uses a physical address. Preserve it through
    // the high alias before the low identity map disappears.
    gdtr.address+=HIGH;
    __asm__ volatile("lgdt %0; mov %1,%%cr3" :: "m"(gdtr),"r"(next) : "memory");
    uint64_t active;
    __asm__ volatile("mov %%cr3,%0; sgdt %1; sidt %2"
                     : "=r"(active),"=m"(gdtr),"=m"(idtr) :: "memory");
    if(active!=next || gdtr.address!=HIGH+0x100000 ||
       !gates_valid(&idtr,(uint64_t)master_boot_idt64,(uint64_t)vstart_trap_handler,master_boot_idt64) ||
       args->Version!=kBootArgsVersion || args->deviceTreeP+4096ULL!=free_start)STOP();
#ifdef BLADE_CPU
    extern int blade_cpu_ready(void);
    if(!blade_cpu_ready())STOP();
#endif
#ifdef BLADE_CLOCK
    extern void blade_enter_clock(uint64_t);
    blade_enter_clock(fb);
    STOP();
}
__attribute__((noreturn)) void blade_clock_banner(uint64_t fb,unsigned stride){
    banner((volatile unsigned *)fb,stride);
#else
    banner((volatile unsigned *)fb,args->Video.v_rowBytes/4);
#endif
    __asm__ volatile("mfence" ::: "memory");
    STOP();
}

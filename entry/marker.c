#include <pexpert/i386/boot.h>
#include "banner.h"
#include "window.h"
extern volatile uint64_t BootPML4[];
static volatile uint64_t pdpt[512] __attribute__((aligned(4096)));
static volatile uint64_t pd[512] __attribute__((aligned(4096)));
static volatile uint64_t pt[512] __attribute__((aligned(4096)));
#define PHYS(x) ((uint64_t)(x)-0xffffff8000000000ULL)

#ifdef BLADE_IDT
#include "idt.h"
#ifdef BLADE_PLATFORM
#define END_OFFSET (256ULL*1024+4096)
#else
#define END_OFFSET (256ULL*1024)
#endif
extern uint64_t master_boot_idt64[];
extern void vstart_trap_handler(void);
__attribute__((noreturn)) void blade_checkpoint(const boot_args *args, uint64_t free_start) {
    struct BladeIdtr idtr;
    __asm__ volatile("sidt %0" : "=m"(idtr) :: "memory");
    if (!gates_valid(&idtr,(uint64_t)master_boot_idt64,(uint64_t)vstart_trap_handler,
                     master_boot_idt64) || !args || args->kaddr!=0x200000 ||
        free_start!=(uint64_t)args->kaddr+args->ksize ||
        args->MemoryMap!=(uint64_t)(args+1) || free_start!=args->MemoryMap+END_OFFSET ||
        !args->MemoryMapSize || args->MemoryMapSize>256*1024)
        for (;;) __asm__ volatile("cli; hlt");
#else
__attribute__((noreturn)) void blade_checkpoint(const boot_args *args) {
#endif
    __asm__ volatile("cli" ::: "memory");
    if (args && args->Version==kBootArgsVersion && args->Video.v_depth==32 &&
        args->Video.v_width>=256 && args->Video.v_height>=40) {
        uint64_t base=framebuffer_window(args->Video.v_baseAddr,args->Video.v_rowBytes,
            &BootPML4[1],pdpt,pd,pt,PHYS(pdpt),PHYS(pd),PHYS(pt));
        if (base) {
            __asm__ volatile("mov %%cr3,%%rax; mov %%rax,%%cr3" ::: "rax","memory");
            banner((volatile unsigned *)base,args->Video.v_rowBytes/4);
            __asm__ volatile("mfence" ::: "memory");
        }
    }
    for (;;) __asm__ volatile("cli; hlt");
}

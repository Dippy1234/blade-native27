#include <pexpert/i386/boot.h>
#include "banner.h"
#include "window.h"
extern volatile uint64_t BootPML4[];
static volatile uint64_t pdpt[512] __attribute__((aligned(4096)));
static volatile uint64_t pd[512] __attribute__((aligned(4096)));
static volatile uint64_t pt[512] __attribute__((aligned(4096)));
#define PHYS(x) ((uint64_t)(x)-0xffffff8000000000ULL)

__attribute__((noreturn)) void blade_checkpoint(const boot_args *args) {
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

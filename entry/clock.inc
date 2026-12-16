// The assembly wrapper resets RSP. Do not reference its caller's stack afterwards.
static uint64_t blade_clock_fb;
__attribute__((noreturn,noinline)) void blade_enter_clock(uint64_t fb)
{
    blade_clock_fb=fb;
    early_boot=0;
    x86_init_wrapper((uintptr_t)i386_init,cpu_datap(0)->cpu_int_stack_top);
    for (;;) __asm__ volatile("cli; hlt");
}
extern void blade_clock_banner(uint64_t fb,unsigned stride);

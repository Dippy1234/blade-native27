// Match only the native Blade clock profile admitted by the research kernel.
static inline uint64_t blade_art(uint32_t signature,uint32_t divisor,uint32_t multiplier,uint32_t hz){
#ifdef BLADE_SURFACE
 // Surface Laptop Studio, i7-11370H: its own check screen on 21 December 2026.
 if((signature&0x0fff0ff0U)!=0x000806c0U||divisor!=2||multiplier!=172||hz!=38400000)return 0;
#else
 if((signature&0x0fff0ff0U)!=0x000806d0U||divisor!=2||multiplier!=120||hz!=38400000)return 0;
#endif
 return hz;
}
static inline uint64_t native_art(void){
 uint32_t a,b,c,d;
 __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0),"c"(0));
 if(a<0x15||b!=0x756e6547||d!=0x49656e69||c!=0x6c65746e)return 0;
 __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
 if(c&0x80000000U)return 0;
 uint32_t signature=a;
 __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x15),"c"(0));
 return blade_art(signature,a,b,c);
}

// Verify the contiguous four-level allocation made before early_random().
#define BLADE_PT_PAGES 506U
#define BLADE_PT_BYTES (4096ULL*BLADE_PT_PAGES)
static inline __attribute__((always_inline)) int
blade_tables_ok(const volatile uint64_t *base,uint64_t physical,uint64_t end){
    if(!base || physical<0x200000 || (physical&4095) ||
       end!=physical+BLADE_PT_BYTES || end>500ULL*512*4096)return 0;
    for(unsigned i=0;i<500*512;i++){
        uint64_t expected=i<(end>>12)?(4096ULL*i|3):0;
        if(base[i]!=expected)return 0;
    }
    for(unsigned i=0;i<4*512;i++){
        uint64_t expected=i<500?(physical+4096ULL*i+3):0;
        if(base[500*512+i]!=expected)return 0;
    }
    for(unsigned i=0;i<512;i++){
        uint64_t expected=i<4?(physical+4096ULL*(500+i)+3):0;
        if(base[504*512+i]!=expected)return 0;
        if(base[505*512+i]!=(i==511?physical+4096ULL*504+3:0))return 0;
    }
    return 1;
}

// Diagnostic-only high framebuffer window in the inactive idle page tables.
// Reserve slot 492 only until the checkpoint halt. Reject any direct-map alias.
static inline __attribute__((always_inline)) uint64_t idle_window(uint64_t fb,unsigned row,uint64_t direct_end,
        volatile uint64_t *root,volatile uint64_t *pages,uint64_t pa,uint64_t kernel_end){
    const uint64_t nx=1ULL<<63;
    const unsigned slot=492;
    uint64_t offset=fb&4095,span=40ULL*row;
    if (!root || !pages || !direct_end || (direct_end&4095) || fb<direct_end ||
        (fb&3) || row<1024 || row>32768 || (row&3) || fb>(1ULL<<46)-span ||
        (pa&4095) || pa<0x200000 || kernel_end>direct_end || kernel_end<12288 ||
        pa>kernel_end-12288 || root[slot])return 0;
    for(unsigned i=0;i<3*512;i++)if(pages[i])return 0;
    for(unsigned i=0;4096*i<offset+span;i++)
        pages[1024+i]=nx|(fb-offset+4096*i)|0x1b;
    pages[512]=nx|(pa+8192)|3;
    pages[0]=nx|(pa+4096)|3;
    root[slot]=nx|pa|3;
    return 0xffff000000000000ULL|((uint64_t)slot<<39)|offset;
}

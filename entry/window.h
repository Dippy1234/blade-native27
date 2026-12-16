// Populate a single 2 MiB window in an unused PML4 slot. Tables start zeroed.
// Reject a span straddling the identity boundary to avoid conflicting cache types.
static inline __attribute__((always_inline)) uint64_t framebuffer_window(uint64_t base, unsigned row,
        volatile uint64_t *slot, volatile uint64_t *pdpt, volatile uint64_t *pd,
        volatile uint64_t *pt, uint64_t pdpt_pa, uint64_t pd_pa, uint64_t pt_pa) {
    uint64_t offset=base&4095, span=40ULL*row;
    if (!base || (base&3) || row<1024 || row>32768 || (row&3) ||
        base>(1ULL<<46)-span) return 0;
    if (base+span<=(1ULL<<32)) return base;
    if (base<(1ULL<<32) || *slot || ((pdpt_pa|pd_pa|pt_pa)&4095)) return 0;
    for (unsigned i=0; i*4096<offset+span; i++)
        pt[i]=(base-offset+i*4096)|0x1b;
    pd[0]=pt_pa|3;
    pdpt[0]=pd_pa|3;
    *slot=pdpt_pa|3;
    return (1ULL<<39)+offset;
}

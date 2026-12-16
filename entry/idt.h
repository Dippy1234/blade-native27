// XNU's temporary IDT contains 32 identical 64-bit interrupt gates.
struct __attribute__((packed)) BladeIdtr { uint16_t limit; uint64_t address; };
static inline __attribute__((always_inline)) int gates_valid(const struct BladeIdtr *idtr, uint64_t table,
                              uint64_t handler, const volatile uint64_t *gates) {
    if (idtr->limit!=4096 || idtr->address!=table) return 0;
    uint64_t low=(handler&65535) | (8ULL<<16) | (0x8eULL<<40) |
                 ((handler&0xffff0000ULL)<<32);
    for (unsigned i=0;i<32;i++)
        if (gates[2*i]!=low || gates[2*i+1]!=(handler>>32)) return 0;
    return 1;
}

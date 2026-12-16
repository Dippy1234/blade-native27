// Blade-only diagnostic. The fixed page count is valid for 64 GiB plus
// XNU's 4 GiB allowance and a single physical-map PML4 entry.
#define BLADE_INSTALLED (64ULL<<30)
#define BLADE_MAP_PAGES 578U
#define BLADE_MAPPED (68ULL<<30)
static inline __attribute__((always_inline)) int
blade_maps_ok(const volatile uint64_t *p,uint64_t base,uint64_t end,
              unsigned direct,unsigned mirror,uint64_t hib_size,
              uint64_t text_offset,uint64_t text_size){
    if (!p || (base&4095) || base<0x200000 || base>256ULL*1024*1024 ||
        end!=base+BLADE_MAP_PAGES*4096ULL || direct>=256 || mirror>=256 ||
        !hib_size || hib_size>0x100000 || (hib_size&4095) || (text_offset&4095) ||
        text_offset>=hib_size || !text_size || text_size>hib_size-text_offset)return 0;
    const uint64_t nx=1ULL<<63;
    const volatile uint64_t *root=p+505*512,*l3=p+506*512;
    for(unsigned i=0;i<512;i++){
        uint64_t expected=0;
        if(i==511)expected=base+504*4096+3;
        if(i==509)expected=nx|(base+506*4096+3);
        if(i==493)expected=base+575*4096+35;
        if(root[i]!=expected)return 0;
        expected=(i>=direct && i<direct+68)?nx|(base+(507+i-direct)*4096+3):0;
        if(l3[i]!=expected)return 0;
        if(p[575*512+i]!=(i==mirror?base+576*4096+3:0))return 0;
        if(p[576*512+i]!=(i==0?base+577*4096+35:0))return 0;
        uint64_t off=i*4096;
        int code=off>=text_offset && off<text_offset+text_size;
        expected=off<hib_size?(0x100000+off)|(code?1:nx|3):0;
        if(p[577*512+i]!=expected)return 0;
    }
    for(unsigned i=0;i<68*512;i++)
        if(p[507*512+i]!=(nx|((uint64_t)i<<21)|0x83))return 0;
    return 1;
}

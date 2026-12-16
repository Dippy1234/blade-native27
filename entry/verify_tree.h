// Called only after PE_init_platform has installed the tree via SecureDTInit.
static int blade_tree_ok(void){
    DTEntry node;
    const void *value;
    unsigned length;
    if(SecureDTLookupEntry(NULL,"/chosen",&node)!=kSuccess ||
       SecureDTGetProperty(node,"random-seed",&value,&length)!=kSuccess || length!=64)return 0;
    unsigned any=0;
    for(unsigned i=0;i<length;i++)any|=((const unsigned char*)value)[i];
    if(!any || SecureDTLookupEntry(NULL,"/chosen/memory-map",&node)!=kSuccess ||
       SecureDTLookupEntry(NULL,"/efi/platform",&node)!=kSuccess ||
       SecureDTGetProperty(node,"ARTFrequency",&value,&length)!=kSuccess || length!=8)return 0;
    uint64_t hz;
    __builtin_memcpy(&hz,value,sizeof(hz));
    return hz==38400000;
}

#ifdef BLADE_MAPS
static inline int blade_seed_cleared(void){
    DTEntry chosen;
    const void *p;
    unsigned n;
    if(SecureDTLookupEntry(NULL,"/chosen",&chosen)!=kSuccess ||
       SecureDTGetProperty(chosen,"random-seed",&p,&n)!=kSuccess || n!=64)return 0;
    unsigned any=0;
    for(unsigned i=0;i<n;i++)any|=((const volatile unsigned char*)p)[i];
    return any==0;
}
#endif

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

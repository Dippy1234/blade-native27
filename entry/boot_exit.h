// The caller reserves the stack, boot_args and a map buffer before this call.
#define BLADE_MAP_CAPACITY (256*1024)
#define INVALID_KEY 0x8000000000000002ULL
enum Result { CANCEL, EXITED, STOP, TREE_FAILED, RAM_FAILED, VERIFIED, COPY_FAILED, BAD_MAPPING };

#ifndef BLADE_RETURN_ONLY
// XNU takes the areas in the order they come and needs them rising (vm_resident.c: "pnum > vm_page_get(vm_pages_count - 1)->vmp_phys_page").
// Firmware may list them in any order: UEFI promises none, and a loader of another size was enough for a low area at the end (2026-12-23, the logo).
// Nothing in the firmware changes: this is our copy, and its key stays good.
static void sort_map(B *map,U size,U stride){
    for(U i=stride;i<size;i+=stride)
        for(U j=i;j&&*(U*)(map+j+8)<*(U*)(map+j-stride+8);j-=stride)
            for(U k=0;k<stride;k++){
                volatile B *a=map+j+k,*b=map+j-stride+k;
                B t=*a;*a=*b;*b=t;
            }
}
static enum Result leave_firmware(Services *s,void *image,boot_args *args,
                                  U first,U limit,U transition,U stack,D extra_map_page){
    U (*get_map)(U*,B*,U*,U*,D*)=s->slot[4];
    U (*finish)(void*,U)=s->slot[26];
    if(extra_map_page>1)return CANCEL;
    U map_offset=sizeof(*args)+4096ULL*extra_map_page;
    B *buffer=(B*)args+map_offset;
    if(!get_map||!finish||stack<first||stack-first<8192||limit>0x100000000ULL||
       stack>=limit||limit-stack<map_offset+BLADE_MAP_CAPACITY)return CANCEL;
    for(int attempt=0;attempt<2;attempt++){
        U size=BLADE_MAP_CAPACITY,key=0,stride=0;
        D version=0;
        if(get_map(&size,buffer,&key,&stride,&version)||
           !loader_range_owned(buffer,size,stride,version,BLADE_MAP_CAPACITY,first,limit))
            return attempt?STOP:CANCEL;
        sort_map(buffer,size,stride);
        args->MemoryMap=stack+map_offset;
        args->MemoryMapSize=size;
        args->MemoryMapDescriptorSize=stride;
        args->MemoryMapDescriptorVersion=version;
        if(!check_translation(buffer,size,stride,transition,stack))return attempt?STOP:BAD_MAPPING;
        U status=finish(image,key);
        if(!status)return EXITED;
        if(status!=INVALID_KEY)return STOP;
    }
    return STOP;
}
#endif

// The caller reserves the stack, boot_args and a map buffer before this call.
#define BLADE_MAP_CAPACITY (256*1024)
#define INVALID_KEY 0x8000000000000002ULL
enum Result { CANCEL, EXITED, STOP, TREE_FAILED, RAM_FAILED, VERIFIED, COPY_FAILED, BAD_MAPPING };

#ifndef BLADE_RETURN_ONLY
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

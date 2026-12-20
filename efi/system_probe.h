// Read only the exact APFS sibling of this diagnostic's own USB ESP.
#ifndef ESP_SECTORS
#define ESP_SECTORS 131072ULL
#endif
typedef struct {D id; B removable,present,logical,ro,cache,pad[3];D block,align;U last;} Media;
typedef struct BlockIo {U rev;Media *media;void *reset;U (*read)(struct BlockIo*,D,U,U,void*);} BlockIo;
_Static_assert(__builtin_offsetof(Media,last)==24,"EFI_BLOCK_IO_MEDIA");
static int same_bytes(const B *a,const B *b,D n){
 for(D i=0;i<n;i++)if(a[i]!=b[i])return 0;
 return 1;
}
static D usb_prefix(const B *p,const B *guid,D number,U start,U blocks){
 D usb=0;
 for(D i=0;i<2048;){
   D len=acpi_le(p+i+2,2);
   if(len<4||len>2048-i||p[i]==127)return 0;
   if(p[i]==3&&p[i+1]==5&&len==6)usb++;
   if(p[i]==4){
     if(!usb||p[i+1]!=1||len!=42||p[i+40]!=2||p[i+41]!=2||
        acpi_le(p+i+4,4)!=number||acpi_le(p+i+8,8)!=start||acpi_le(p+i+16,8)!=blocks||
        !same_bytes(p+i+24,guid,16)||acpi_le(p+i+42,4)!=0x0004ff7f)return 0;
     return i;
   }
   i+=len;
 }
 return 0;
}
static int apfs_match(BlockIo *io){
 static B scratch[8192];
 B *data=(B*)(((U)scratch+4095)&~4095ULL);
 Media *m=io->media;
 if(!m||!m->present||!m->logical||m->block!=512||m->last!=ROOT_SECTORS-1||
    m->align>4096||(m->align&&(m->align&(m->align-1)))||!io->read)return 0;
 D id=m->id;
#ifdef BLADE_WRITABLE_ROOT
 // macOS writes to this container, so no block keeps its contents. Check that it is an intact APFS
 // superblock of the right container and size; the kernel checks the volume and the system version.
 if(io->read(io,id,0,4096,data))return 0;
 U a=0,b=0,mod=0xffffffffULL;
 for(D j=8;j<4096;j+=4){a+=acpi_le(data+j,4);b+=a;}
 U lo=mod-(a+b)%mod,hi=mod-(lo+a)%mod;
 return acpi_le(data,8)==(lo|(hi<<32))&&acpi_le(data+32,4)==0x4253584e&&acpi_le(data+36,4)==4096&&
        acpi_le(data+40,8)==ROOT_SECTORS/8&&same_bytes(data+72,container_id,16);
#else
 for(D i=0;i<sizeof(root_blocks)/sizeof(root_blocks[0]);i++){
   if(root_blocks[i][0]>=ROOT_SECTORS/8||io->read(io,id,root_blocks[i][0]*8,4096,data))return 0;
   U a=0,b=0,mod=0xffffffffULL;
   for(D j=8;j<4096;j+=4){a+=acpi_le(data+j,4);b+=a;}
   U lo=mod-(a+b)%mod,hi=mod-(lo+a)%mod;
   if(acpi_le(data,8)!=(lo|(hi<<32))||acpi_le(data,8)!=root_blocks[i][1])return 0;
 }
 return acpi_le(data+32,4)==0x42535041&&acpi_le(data+964,2)==1&&same_bytes(data+240,volume_id,16);
#endif
}
static int system_sibling(Services *s,void *device){
 Guid path={0x09576e91,0x6d3f,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 Guid block={0x964e5b21,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 U (*list)(D,Guid*,void*,U*,void***)=s->slot[36];
 U (*release)(void*)=s->slot[6];
 B *boot=0;
 if(handle(device,&path,(void**)&boot)||!boot)return 0;
 D prefix=usb_prefix(boot,esp_id,1,2048,ESP_SECTORS);
 void **devices=0,*match=0;
 U n=0;
 if(!prefix||list(2,&block,0,&n,&devices)||!devices)return 0;
 if(n<=4096)for(U i=0;i<n;i++){
   B *p=0;
   if(handle(devices[i],&path,(void**)&p)||!p)continue;
   if(usb_prefix(p,partition_id,2,ROOT_START,ROOT_SECTORS)!=prefix||!same_bytes(p,boot,prefix))continue;
   if(match){match=0;break;}
   match=devices[i];
 }
 BlockIo *io=0;
 if(release(devices)||!match||handle(match,&block,(void**)&io)||!io)return 0;
 return apfs_match(io);
}

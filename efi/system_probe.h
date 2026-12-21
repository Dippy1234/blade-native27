// Read only the exact APFS sibling of this diagnostic's own USB ESP.
#ifndef ESP_SECTORS
#define ESP_SECTORS 131072ULL
#endif
#ifndef PART_SECTORS
#define PART_SECTORS ROOT_SECTORS     // the partition is exactly the container, except on the Surface's internal drive
#endif
typedef struct {D id; B removable,present,logical,ro,cache,pad[3];D block,align;U last;} Media;
typedef struct BlockIo {U rev;Media *media;void *reset;U (*read)(struct BlockIo*,D,U,U,void*);} BlockIo;
_Static_assert(__builtin_offsetof(Media,last)==24,"EFI_BLOCK_IO_MEDIA");
static int same_bytes(const B *a,const B *b,D n){
 for(D i=0;i<n;i++)if(a[i]!=b[i])return 0;
 return 1;
}
__attribute__((unused)) static D usb_prefix(const B *p,const B *guid,D number,U start,U blocks){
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
#ifdef BLADE_RECOVERY
// Apple's Recovery (BaseSystem) is one HFS+ volume filling the partition: check its header and size.
static int apfs_match(BlockIo *io){
 static B scratch[8192];
 B *data=(B*)(((U)scratch+4095)&~4095ULL);
 Media *m=io->media;
 if(!m||!m->present||!m->logical||m->block!=512||m->last!=ROOT_SECTORS-1||!io->read||io->read(io,m->id,0,4096,data))return 0;
 B *h=data+1024;
 D block=(D)h[40]<<24|(D)h[41]<<16|(D)h[42]<<8|h[43],count=(D)h[44]<<24|(D)h[45]<<16|(D)h[46]<<8|h[47];
 return h[0]=='H'&&h[1]=='+'&&h[2]==0&&h[3]==4&&block>=512&&(U)block*count<=ROOT_SECTORS*512&&(U)block*count+(U)block*16>ROOT_SECTORS*512;
}
#else
static int apfs_match(BlockIo *io){
 static B scratch[8192];
 B *data=(B*)(((U)scratch+4095)&~4095ULL);
 Media *m=io->media;
#ifdef BLADE_INTERNAL_ROOT
 // The Surface's drive: "Use the Whole Drive" grows the partition and its container to the end of the disk, so the size is
 // at least the installed one; which partition and container it is stays fixed by their IDs.
 if(!m||!m->present||!m->logical||m->block!=512||m->last<PART_SECTORS-1||
#else
 if(!m||!m->present||!m->logical||m->block!=512||m->last!=PART_SECTORS-1||
#endif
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
#ifdef BLADE_INTERNAL_ROOT
        acpi_le(data+40,8)>=ROOT_SECTORS/8&&acpi_le(data+40,8)<=(m->last+1)/8&&same_bytes(data+72,container_id,16);
#else
        acpi_le(data+40,8)==ROOT_SECTORS/8&&same_bytes(data+72,container_id,16);
#endif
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
#endif
#ifdef BLADE_INTERNAL_ROOT
// macOS 27 on the Surface's internal NVMe drive (put there by the stick's installer, blade27/result.txt): exactly one block
// device whose path is an NVMe namespace, then GPT partition 2 at ROOT_START, PART_SECTORS long, with the recorded ID.
static int nvme_partition(const B *p){
 int nvme=0;
 for(D i=0;i<2048;){
   D len=acpi_le(p+i+2,2);
   if(len<4||len>2048-i||p[i]==127)return 0;
   if(p[i]==3&&p[i+1]==5)return 0;                       // anything on USB is not it
   if(p[i]==3&&p[i+1]==23)nvme=1;
   if(p[i]==4&&p[i+1]==1)
     return nvme&&len==42&&p[i+40]==2&&p[i+41]==2&&acpi_le(p+i+4,4)==2&&acpi_le(p+i+8,8)==ROOT_START&&
            acpi_le(p+i+16,8)>=PART_SECTORS&&same_bytes(p+i+24,partition_id,16)&&acpi_le(p+i+42,4)==0x0004ff7f;
   i+=len;
 }
 return 0;
}
static int system_sibling(Services *s,void *device){
 (void)device;
 Guid path={0x09576e91,0x6d3f,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 Guid block={0x964e5b21,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 U (*list)(D,Guid*,void*,U*,void***)=s->slot[36];
 U (*release)(void*)=s->slot[6];
 void **devices=0,*match=0;
 U n=0;
 if(list(2,&block,0,&n,&devices)||!devices)return 0;
 if(n<=4096)for(U i=0;i<n;i++){
   B *p=0;
   if(handle(devices[i],&path,(void**)&p)||!p||!nvme_partition(p))continue;
   if(match){match=0;break;}
   match=devices[i];
 }
 BlockIo *io=0;
 if(release(devices)||!match||handle(match,&block,(void**)&io)||!io)return 0;
 return apfs_match(io);
}
#else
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
#endif

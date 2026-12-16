#include <assert.h>
#include <stdio.h>
#include <string.h>
#define BLADE_PREFLIGHT
#include "../efi/main.c"
#include <stdlib.h>
#include "apple_dt.inc"
static FILE *disk;
static D reads,damage,duplicate;
static B esp[52],apfs[52];
static U read_blocks(BlockIo *io,D id,U lba,U n,void *buf){
 assert(io&&id==33&&n==4096&&lba<=ROOT_SECTORS-8&&((U)buf&4095)==0);
 assert(fseek(disk,(ROOT_START+lba)*512,SEEK_SET)==0);
 assert(fread(buf,1,n,disk)==n);
 if(++reads==damage)((B*)buf)[1024]^=1;
 return 0;
}
static Media media={.present=1,.logical=1,.block=512,.id=33,.last=ROOT_SECTORS-1,.align=4096};
static BlockIo io={.media=&media,.read=read_blocks};
static void *devices[]={esp,apfs,apfs};
static U list(D by,Guid *g,void *key,U *n,void ***out){
 assert(by==2&&g->a==0x964e5b21&&!key);
 *out=devices;*n=duplicate?3:2;return 0;
}
static U handle(void *dev,Guid *g,void **out){
 if(g->a==0x09576e91)*out=dev;
 else {assert(g->a==0x964e5b21&&dev==apfs);*out=&io;}
 return 0;
}
static U release(void *p){assert(p==devices);return 0;}
static void path(B *p,D num,U start,U blocks,const B *guid){
 B usb[]={3,5,6,0,2,0,4,1,42,0};
 memcpy(p,usb,10);memcpy(p+10,&num,4);memcpy(p+14,&start,8);
 memcpy(p+22,&blocks,8);memcpy(p+30,guid,16);
 B tail[]={2,2,127,255,4,0};memcpy(p+46,tail,6);
}
int main(int argc,char **argv){
 assert(argc==2);
 disk=fopen(argv[1],"rb");assert(disk);
 path(esp,1,2048,131072,esp_id);
 path(apfs,2,ROOT_START,ROOT_SECTORS,partition_id);
 Services s={.slot={[16]=handle,[36]=list,[6]=release}};
 #define MATCH() system_sibling(&s,esp)
 const D blocks=sizeof(root_blocks)/sizeof(root_blocks[0]);
 assert(MATCH()&&reads==blocks);
 _Alignas(8) B data[4096],seed[64]={1};
 Tree tree={data,0,sizeof(data)};
 BladeIdentity ids={ROOT_VOLUME,ROOT_PARTITION};
 assert(make_tree(&tree,seed,sizeof(seed),&ids,38400000));
 SecureDTInit(data,tree.n);
 DTEntry chosen;
 const void *value;unsigned len;
 assert(SecureDTLookupEntry(NULL,"/chosen",&chosen)==kSuccess);
 assert(SecureDTGetProperty(chosen,"blade-volume-uuid",&value,&len)==kSuccess);
 assert(len==37&&!memcmp(value,ROOT_VOLUME,37));
 assert(SecureDTGetProperty(chosen,"blade-partition-uuid",&value,&len)==kSuccess);
 assert(len==37&&!memcmp(value,ROOT_PARTITION,37));
 for(damage=1;damage<=blocks;damage++){reads=0;assert(!MATCH()&&reads==damage);}
 reads=damage=0;
 duplicate=1;assert(!MATCH());duplicate=0;
 apfs[4]++;assert(!MATCH());apfs[4]--;
 esp[0]=1;assert(!MATCH());esp[0]=3;
 apfs[30]^=1;assert(!MATCH());apfs[30]^=1;
 esp[30]^=1;assert(!MATCH());esp[30]^=1;
 media.logical=0;assert(!MATCH());media.logical=1;
 media.last--;assert(!MATCH());media.last++;
 assert(!reads);
 fclose(disk);
}

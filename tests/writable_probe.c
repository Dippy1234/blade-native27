// The desktop loader's check of a container that macOS has written to.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define BLADE_PREFLIGHT
#include "../efi/main.c"
#include <stdlib.h>
static _Alignas(4096) B block[4096];
static D reads;
static U read_block(BlockIo *io,D id,U lba,U n,void *buf){
 assert(io&&id==33&&!lba&&n==4096);reads++;memcpy(buf,block,n);return 0;
}
static void seal(void){
 U a=0,b=0,mod=0xffffffffULL;
 for(D j=8;j<4096;j+=4){a+=acpi_le(block+j,4);b+=a;}
 U lo=mod-(a+b)%mod,hi=mod-(lo+a)%mod,sum=lo|(hi<<32);
 memcpy(block,&sum,8);
}
int main(int argc,char **argv){
 assert(argc==3);
 FILE *disk=fopen(argv[1],"rb");assert(disk);
 assert(!fseek(disk,strtoul(argv[2],0,10)*512,SEEK_SET)&&fread(block,1,4096,disk)==4096);fclose(disk);
 Media media={.present=1,.logical=1,.block=512,.id=33,.last=ROOT_SECTORS-1,.align=4096};
 BlockIo io={.media=&media,.read=read_block};
 assert(apfs_match(&io)&&reads==1);
 block[16]+=9;assert(!apfs_match(&io));seal();assert(apfs_match(&io));      // a later transaction, sealed again
 block[72]^=1;seal();assert(!apfs_match(&io));block[72]^=1;                 // another container
 block[40]^=1;seal();assert(!apfs_match(&io));block[40]^=1;                 // another size
 block[32]^=1;seal();assert(!apfs_match(&io));block[32]^=1;
 seal();assert(apfs_match(&io));
 media.last--;assert(!apfs_match(&io));
}

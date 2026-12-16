#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "../efi/handoff.c"
#include "apple_dt.inc"
int main(int argc,char **argv){
 assert(argc==2||argc==3);
 uint64_t end=strtoull(argv[1],0,10);
 BladeIdentity id={"11111111-1111-4111-8111-111111111111","22222222-2222-4222-8222-222222222222"};
 uint64_t hz=blade_art(0x806d1,2,120,38400000);
 assert(hz==38400000&&hz*120/2==2304000000ULL);
 assert(!blade_art(0x806c1,2,120,38400000)&&!blade_art(0x806d1,0,120,38400000));
 assert(!blade_art(0x806d1,2,120,24000000)&&!blade_art(0x806d1,2,0,38400000));
 uint8_t seed[64]={0};
 _Alignas(8) uint8_t storage[1024];
 Tree t={storage,0,sizeof(storage)};
 assert(!make_tree(&t,seed,64,&id,hz));
 for(unsigned i=0;i<64;i++)seed[i]=(uint8_t)(i+1); // synthetic fixture only
 assert(!make_tree(&t,seed,63,&id,hz));
 BladeIdentity bad=id;
 memcpy(bad.volume,id.partition,37);
 assert(!make_tree(&t,seed,64,&bad,hz)&&!t.n);
 bad=id;bad.partition[36]='X';assert(!make_tree(&t,seed,64,&bad,hz)&&!t.n);
 assert(!make_tree(&t,seed,64,NULL,hz)&&!t.n);
 Tree shortbuf={storage,0,32};
 assert(!make_tree(&shortbuf,seed,64,&id,hz));
 assert(make_tree(&t,seed,64,&id,hz));
 SecureDTInit(storage,t.n);
 DTEntry chosen,mm;
 const void *ptr;
 unsigned len;
 assert(SecureDTLookupEntry(NULL,"/chosen",&chosen)==kSuccess);
 assert(SecureDTLookupEntry(NULL,"/chosen/memory-map",&mm)==kSuccess);
 DTEntry platform;
 assert(SecureDTLookupEntry(NULL,"/efi/platform",&platform)==kSuccess);
 assert(SecureDTGetProperty(platform,"ARTFrequency",&ptr,&len)==kSuccess);
 assert(len==8&&!memcmp(ptr,&hz,8));
 DTEntry root;
 assert(SecureDTLookupEntry(NULL,"/",&root)==kSuccess);
 assert(SecureDTGetProperty(root,"compatible",&ptr,&len)==kSuccess);
 assert(len==5&&!memcmp(ptr,"ACPI",5));
 assert(SecureDTGetProperty(chosen,"blade-volume-uuid",&ptr,&len)==kSuccess);
 assert(len==37&&!memcmp(ptr,id.volume,37));
 assert(SecureDTGetProperty(chosen,"blade-partition-uuid",&ptr,&len)==kSuccess);
 assert(len==37&&!memcmp(ptr,id.partition,37));
 assert(SecureDTGetProperty(chosen,"random-seed",&ptr,&len)==kSuccess);
 assert(len==64&&!memcmp(ptr,seed,len));
 assert(SecureDTLookupEntry(NULL,"/chosen/missing",&mm)==kError);
 Rehearsal r={.art=hz,.args=0x80000,.map=0x81000,.tree=0x82000,.system=0x90000,
   .kernel=0x200000,.end=end,.fb=0x140000000ULL,.fb_size=4ULL*2560*1440,
   .map_size=144,.stride=48,.version=1,.width=2560,.height=1440,.pixels=2560,.format=1};
 boot_args args;
 r.fb_size--;assert(!make_args(&args,&r,&t));r.fb_size++;
 r.map+=1ULL<<32;assert(!make_args(&args,&r,&t));r.map-=1ULL<<32;
 r.tree=r.args;assert(!make_args(&args,&r,&t));r.tree=0x82000;
 r.format=3;assert(!make_args(&args,&r,&t));r.format=1;
 r.kc_header=end;assert(!make_args(&args,&r,&t));
 r.kc_header=0x200001;assert(!make_args(&args,&r,&t));
 r.kc_header=argc==3?strtoull(argv[2],0,10):0;
 if(argc==3){
   r.payload_end=end;
   r.args=end+8192;r.tree=end+12288;r.map=end+16384;
   assert(!make_args(&args,&r,&t));
   r.end=r.map+262144;
   r.tree-=4096;assert(!make_args(&args,&r,&t));r.tree+=4096;
 }
 t.n=0;
 assert(blade_prepare(&args,&r,&t,seed,64,&id));
 assert(args.Video.v_baseAddr==r.fb&&args.Video.v_rowBytes==10240);
 assert(fwrite(&args,1,sizeof(args),stdout)==4096);
 assert(fwrite(storage,1,t.n,stdout)==t.n);
}

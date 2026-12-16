#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "../efi/handoff.c"
#include "apple_dt.inc"
int main(int argc,char **argv){
 assert(argc==2);
 uint64_t end=strtoull(argv[1],0,10);
 uint8_t seed[64]={0};
 _Alignas(8) uint8_t storage[1024];
 Tree t={storage,0,sizeof(storage)};
 assert(!make_tree(&t,seed,64));
 for(unsigned i=0;i<64;i++)seed[i]=(uint8_t)(i+1); // synthetic fixture only
 assert(!make_tree(&t,seed,63));
 Tree shortbuf={storage,0,32};
 assert(!make_tree(&shortbuf,seed,64));
 assert(make_tree(&t,seed,64));
 SecureDTInit(storage,t.n);
 DTEntry chosen,mm;
 const void *ptr;
 unsigned len;
 assert(SecureDTLookupEntry(NULL,"/chosen",&chosen)==kSuccess);
 assert(SecureDTLookupEntry(NULL,"/chosen/memory-map",&mm)==kSuccess);
 assert(SecureDTGetProperty(chosen,"random-seed",&ptr,&len)==kSuccess);
 assert(len==64&&!memcmp(ptr,seed,len));
 assert(SecureDTLookupEntry(NULL,"/chosen/missing",&mm)==kError);
 Rehearsal r={.args=0x80000,.map=0x81000,.tree=0x82000,.system=0x90000,
   .kernel=0x200000,.end=end,.fb=0x140000000ULL,.fb_size=4ULL*2560*1440,
   .map_size=144,.stride=48,.version=1,.width=2560,.height=1440,.pixels=2560,.format=1};
 boot_args args;
 r.fb_size--;assert(!make_args(&args,&r,&t));r.fb_size++;
 r.map+=1ULL<<32;assert(!make_args(&args,&r,&t));r.map-=1ULL<<32;
 r.tree=r.args;assert(!make_args(&args,&r,&t));r.tree=0x82000;
 r.format=3;assert(!make_args(&args,&r,&t));r.format=1;
 t.n=0;
 assert(blade_prepare(&args,&r,&t,seed,64));
 assert(args.Video.v_baseAddr==r.fb&&args.Video.v_rowBytes==10240);
 assert(fwrite(&args,1,sizeof(args),stdout)==4096);
 assert(fwrite(storage,1,t.n,stdout)==t.n);
}

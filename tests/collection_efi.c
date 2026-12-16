#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#define BLADE_PREFLIGHT
#include "../efi/main.c"
#include "mock_files.h"
static int fail_alloc,live,mode,pages_live;
static _Alignas(4096) B ram[BLADE_SIZE+8192];
static U target;
static U claim(D how,D type,U count,U *address){
 assert(how==2&&type==2&&count==sizeof(ram)/4096&&*address==target&&!pages_live);
 if(!mode)return 1;
 pages_live=1;
 *address=(U)ram;
 return 0;
}
static U discard(U address,U count){
 assert(address==(U)ram&&pages_live&&count==sizeof(ram)/4096);
 pages_live=0;
 return 0;
}
static U allocate(D type,U bytes,void **out){
 assert(type==2&&bytes==BLADE_SIZE&&!live);
 if(fail_alloc)return 1;
 *out=malloc(bytes);assert(*out);live=1;return 0;
}
static U release(void *p){assert(live&&p);free(p);live=0;return 0;}
static void check(const W *msg){
 Services s={.slot={[2]=claim,[3]=discard,[5]=allocate,[6]=release,[16]=handle}};
 closes=0;
 target=mode==1?(U)ram:0x100000;
 const W *got=mode==1?stage_collection(&s,&file,target):preflight(&s,&image);
 while(*msg)assert(*msg++==*got++);
 assert(!*got&&!live&&!pages_live&&closes==(mode==1?0:missing?1:2));
}
int main(int argc,char **argv){
 assert(argc==2);
 FILE *f=fopen(argv[1],"rb");
 assert(f&&fread(buf,1,sizeof(buf),f)==sizeof(buf)&&fgetc(f)==EOF);
 fclose(f);
 check(L"SHA-256 matched, fixed range unavailable");
 mode=2;check(L"Unexpected allocation address");
 mode=1;ram[BLADE_SIZE]=42;
 check(L"Staged at 1 MiB, SHA-256 matched (unsigned)");
 assert(!memcmp(ram,buf,BLADE_SIZE)&&ram[BLADE_SIZE]==42);
 short_read=1;check(L"Collection read failed");short_read=0;
 buf[BLADE_SIZE-1]^=1;check(L"Digest mismatch");
 mode=0;length--;check(L"Collection size mismatch");length++;
 fail_alloc=1;check(L"Collection allocation failed");fail_alloc=0;
 short_read=1;check(L"Collection read failed");short_read=0;
 missing=1;check(L"Research collection missing");
}

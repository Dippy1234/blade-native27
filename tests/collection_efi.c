#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#define BLADE_PREFLIGHT
#include "../efi/main.c"
#include "mock_files.h"
static int fail_alloc,live,mode,pages_live;
static _Alignas(4096) B ram[BLADE_SURVEY_END-0x100000];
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
static U rng_read(Rng *r,Guid *algo,U n,B *out){
 assert(r&&!algo&&n==64);memset(out,0xab,n);return 0;
}
static B dimm[32]={17,32,1,0,[13]=64};
static U next(Smbios *bios,W *handle,B *type,B **rec,void **producer){
 assert(bios&&*type==17&&!producer);
 if(*handle==0xfffe){*rec=dimm;*handle=1;return 0;}
 *handle=0xfffe;return 0x800000000000000eULL;
}
static B computer[27]={1,27,0,1,[8]=9};
static U next_computer(Smbios *bios,W *handle,B *type,B **rec,void **producer){
 assert(bios&&*type==1&&*handle==0xfffe&&!producer);
 *rec=computer;*handle=256;return 0;
}
static U locate_computer(Guid *id,void *reg,void **out){
 static Smbios bios={.next=next_computer};
 assert(id->a==0x03583ff6&&!reg);*out=&bios;return 0;
}
static U locate(Guid *id,void *reg,void **out){
 static Smbios bios={.next=next};
 if(id->a==0x03583ff6){*out=&bios;return 0;}
 static Rng rng={.get=rng_read};
 assert(!reg&&id->a==0x3152bca5);*out=&rng;return 0;
}
static U snapshot(U *n,B *data,U *key,U *stride,D *version){
 assert(*n==BLADE_MAP_CAP&&pages_live);
 U map[]={2,0x200000,0,(BLADE_SURVEY_END-0x200000)/4096,0,0,2,0x100000,0,256,0,0,
          6,0x90000,0,1,1ULL<<63,77,5,0x91000,0,1,1ULL<<63,88};
 memcpy(data,map,sizeof(map));*key=42;*stride=48;*version=1;*n=sizeof(map);return 0;
}
static void check(const W *msg){
 Services s={.slot={[4]=snapshot,[37]=locate,[2]=claim,[3]=discard,[5]=allocate,[6]=release,[16]=handle}};
 closes=0;
 target=mode==1?(U)ram:0x100000;
 const W *got=mode==1?stage_collection(&s,&file,target):preflight(&s,&image);
 while(*msg)assert(*msg++==*got++);
 assert(!*got&&!live&&!pages_live&&closes==(mode==1?0:missing?1:2));
}
int main(int argc,char **argv){
 assert(argc==2);
 assert(survey_cpu()[0]=='p'); // host test is unprivileged
 assert(entry_state(0x80000001,32,1<<20)[0]=='p');
 assert(entry_state(0x80000001,32|4096,1<<20)[0]=='5');
 assert(entry_state(0x80000001,32|(1<<17),1<<20)[0]=='P');
 assert(entry_state(0x80000001,32|(1<<23),1<<20)[0]=='C');
 assert(entry_state(0x80000001,32,0)[0]=='N');
 Services services={.slot={[37]=locate}};
 assert(installed(&services)==16ULL<<30);
 dimm[12]=255;dimm[13]=255;assert(!installed(&services));
 dimm[13]=127;dimm[29]=128;assert(installed(&services)==32ULL<<30);
 dimm[1]=31;assert(!installed(&services));dimm[1]=32;
 dimm[2]=2;assert(!installed(&services));dimm[2]=1;
 Services owner={.slot={[37]=locate_computer}};
 B uuid[16];
 assert(system_id(&owner,uuid)&&uuid[0]==9&&!uuid[15]);
 computer[8]=0;assert(!system_id(&owner,uuid)); // blank
 memset(computer+8,255,16);assert(!system_id(&owner,uuid));
 computer[8]=9;computer[1]=23;assert(!system_id(&owner,uuid)); // SMBIOS 2.0 has no UUID
 B blob[4096];
 Tree plain={blob,0,sizeof(blob)},named={blob,0,sizeof(blob),0,uuid};
 B random[64]={1};
 assert(diagnostic_tree(&plain,random,38400000)&&diagnostic_tree(&named,random,38400000));
 assert(named.n==plain.n+32+4+16);
 FILE *f=fopen(argv[1],"rb");
 assert(f&&fread(buf,1,sizeof(buf),f)==sizeof(buf)&&fgetc(f)==EOF);
 fclose(f);
 check(L"SHA-256 matched, fixed range unavailable");
 mode=2;check(L"Unexpected allocation address");
 mode=1;ram[BLADE_SIZE]=42;
 Info info={.width=2560,.height=1440,.format=1,.stride=2560};
 Mode display={.info=&info,.size=sizeof(info),.base=0x140000000ULL,.bytes=2560*1440*4};
 platform=(Platform){0x90000,&display,1,0x90100,0x90200,2};
 check(L"Boot args and runtime projection built, no transfer");
 boot_args *page=(boot_args*)(ram+BLADE_SIZE+8192);
 assert(page->PhysicalMemorySize==32ULL<<30);
 assert(page->kaddr+page->ksize==PHYSFREE&&page->KC_hdrs_vaddr==BLADE_HEADER);
 assert(page->MemoryMap==PAYLOAD_END+16384&&page->MemoryMapSize==192);
 B *projected=ram+BLADE_SIZE+16384;
 assert(acpi_le(projected+16,8)==0);
 assert(acpi_le(projected+112,8)==(XNU_BASE|0x90000));
 assert(acpi_le(projected+160,8)==(XNU_BASE|0x91000));
 assert(acpi_le(projected+136,8)==77&&acpi_le(projected+184,8)==88);
 U test[]={6,0x80000000,0,1,1ULL<<63,0,5,0x81000000,0,1,1ULL<<63,0};
 #define PROJECT() project_runtime((B*)test,sizeof(test),48,0x80000000,0x80000100,0x80000200,2)
 assert(PROJECT()==RT_ALIAS&&!test[2]&&!test[8]);
 test[1]=0x81000000;assert(PROJECT()==RT_LAYOUT&&!test[2]&&!test[8]);
 test[1]=0x82000000;assert(PROJECT()==RT_COVERAGE&&!test[2]&&!test[8]);
 test[2]=1;assert(PROJECT()==RT_LAYOUT);
 assert(page->deviceTreeP==PAYLOAD_END+12288&&page->Video.v_width==2560);
 for(D j=0;j<4096;j++)assert(!ram[BLADE_SIZE+12288+j]);
 U map[]={2,0x100000,0,sizeof(ram)/4096,0,0,2,0x101000,0,1,0,0};
 assert(owned((B*)map,48,48,1));
 assert(!owned((B*)map,96,48,1)); // overlap
 map[3]--;assert(!owned((B*)map,48,48,1));map[3]++;
 map[0]=7;assert(!owned((B*)map,48,48,1));map[0]=2;
 map[4]=1ULL<<63;assert(!owned((B*)map,48,48,1));
 assert(!owned((B*)map,48,0,1)&&!owned((B*)map,48,48,2));
 assert(!memcmp(ram,buf,BLADE_SIZE)&&ram[BLADE_SIZE]==42);
 short_read=1;check(L"Collection read failed");short_read=0;
 buf[BLADE_SIZE-1]^=1;check(L"Digest mismatch");
 mode=0;length--;check(L"Collection size mismatch");length++;
 fail_alloc=1;check(L"Collection allocation failed");fail_alloc=0;
 short_read=1;check(L"Collection read failed");short_read=0;
 missing=1;check(L"Research collection missing");
}

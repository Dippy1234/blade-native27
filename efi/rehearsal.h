// Live, returning rehearsal only. No root identity is invented for a missing APFS system.
#include "handoff.h"
#include "installed.h"
#include "entry_state.h"
#include "runtime.h"
typedef struct Rng {void *info; U (*get)(struct Rng*,Guid*,U,B*);} Rng;
typedef struct {U system; Mode *mode; int acpi; U runtime,config,count;} Platform;
static Platform platform;
#define PAYLOAD_END (0x100000ULL+BLADE_SIZE)
#define PHYSFREE (PAYLOAD_END+4*4096+BLADE_MAP_CAP)
_Static_assert(BLADE_SURVEY_END-PHYSFREE==(32ULL<<20),"early page-table reserve");
_Static_assert(sizeof(boot_args)==4096,"boot page");
static int owned(const B *map,U n,U stride,D version){
 if(version!=1||stride<40||stride>4096||(stride&7)||!n||n>BLADE_MAP_CAP||n%stride)return 0;
 // Consume unsorted descriptors covering the fixed reservation exactly once.
 U covered=0;
 for(U p=0;p<n;p+=stride){
   const B *d=map+p;
   U a=*(const U*)(d+8),pages=*(const U*)(d+24);
   if((a&4095)||!pages||pages>((~(U)0-a)>>12))return 0;
   U b=a+(pages<<12);
   if(a>=BLADE_SURVEY_END||b<=0x100000)continue;
   if(*(const D*)d!=2||(*(const U*)(d+32)>>63))return 0;
   for(U j=0;j<p;j+=stride){
     const B *prev=map+j;
     U start=*(const U*)(prev+8),end=start+(*(const U*)(prev+24)<<12);
     if(start<b&&a<end)return 0;
   }
   covered+=(b>BLADE_SURVEY_END?BLADE_SURVEY_END:b)-(a<0x100000?0x100000:a);
 }
 return covered==BLADE_SURVEY_END-0x100000;
}
static const W *rehearse(Services *s,B *base){
 Mode *m=platform.mode;
 if(!platform.acpi)return L"Staged, ACPI unavailable";
 if(!m||!m->info||m->size<sizeof(Info))return L"Staged, GOP unavailable";
 Info *i=m->info;
 if((platform.system>=0x100000-119&&platform.system<BLADE_SURVEY_END)||
    (m->base<BLADE_SURVEY_END&&(m->base>=0x100000||m->bytes>0x100000-m->base)))return L"Staged, firmware range conflict";
 U hz=native_art();
 if(!hz)return L"Staged, Blade CPU or ART profile mismatch";
 U bytes=installed(s);
 if(bytes<BLADE_SURVEY_END)return L"Staged, installed RAM unknown";
 Guid id={0x3152bca5,0xeade,0x433d,{0x86,0x2e,0xc0,0x1c,0xdc,0x29,0x1f,0x44}};
 U (*locate)(Guid*,void*,void**)=s->slot[37];
 Rng *rng=0;
 B *args=base+BLADE_SIZE+8192,*tree=args+4096,*map=tree+4096;
 B seed[64];
 const W *status=L"Staged, RNG unavailable";
 if(locate(&id,0,(void**)&rng)||!rng||!rng->get||rng->get(rng,0,64,seed))goto done;
 D any=0;
 for(D j=0;j<64;j++)any|=seed[j];
 Tree t={tree,0,4096};
#ifdef BLADE_SYSTEM
 const BladeIdentity root={ROOT_VOLUME,ROOT_PARTITION};
 if(!any||!make_tree(&t,seed,64,&root,hz))goto done;
#else
 if(!any||!node(&t,"/",2,2)||!prop(&t,"compatible","ACPI",5)||!node(&t,"chosen",2,1)||
    !prop(&t,"random-seed",seed,64)||!node(&t,"memory-map",1,0)||!clock_tree(&t,hz))goto done;
#endif
 U (*getmap)(U*,B*,U*,U*,D*)=s->slot[4];
 U n=BLADE_MAP_CAP,key=0,stride=0; D version=0;
 status=L"Staged, memory map rejected";
 if(getmap(&n,map,&key,&stride,&version)||!owned(map,n,stride,version))goto done;
 Rehearsal r={.args=PAYLOAD_END+8192,.tree=PAYLOAD_END+12288,.map=PAYLOAD_END+16384,
   .system=platform.system,.kernel=0x200000,.end=PHYSFREE,.payload_end=PAYLOAD_END,
   .kc_header=BLADE_HEADER,.fb=m->base,.fb_size=m->bytes,.map_size=n,.stride=stride,
   .version=version,.width=i->width,.height=i->height,.pixels=i->stride,.format=i->format};
 status=L"Staged, boot args rejected";
 if(make_args((boot_args*)args,&r,&t)){
   ((boot_args*)args)->PhysicalMemorySize=bytes;
   RuntimeStatus rt=project_runtime(map,n,stride,platform.system,platform.runtime,platform.config,platform.count);
   if(rt==RT_ALIAS)status=L"Boot args built, EFI config pointer exceeds XNU alias";
   else if(rt==RT_COVERAGE)status=L"Boot args built, runtime tables not covered";
   else if(rt!=RT_OK)status=L"Boot args built, runtime layout unsupported";
   else status=L"Boot args and runtime projection built, no transfer";
 }
done:
 for(D j=0;j<64;j++)((volatile B*)seed)[j]=0;
 for(D j=0;j<4096;j++)((volatile B*)tree)[j]=0;
 return status;
}

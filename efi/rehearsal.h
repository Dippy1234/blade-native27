// Live, returning rehearsal only. No root identity is invented for a missing APFS system.
#include "handoff.h"
#include "installed.h"
#include "entry_state.h"
#ifdef BLADE_ACPI_SNAPSHOT
#include "acpi_snapshot.h"
static U platform_rsdp;
#else
#include "runtime.h"
#endif
typedef struct Rng {void *info; U (*get)(struct Rng*,Guid*,U,B*);} Rng;
typedef struct {U system; Mode *mode; int acpi; U runtime,config,count;} Platform;
static Platform platform;
#ifdef BLADE_COLLECTION_ENTRY
static B *collection_pending;
#endif
#define PAYLOAD_END (0x100000ULL+BLADE_SIZE)
#define PHYSFREE (PAYLOAD_END+4*4096+BLADE_MAP_CAP)
_Static_assert(BLADE_SURVEY_END-PHYSFREE==(32ULL<<20),"early page-table reserve");
_Static_assert(sizeof(boot_args)==4096,"boot page");
#include "owned.h"
static int owned(const B *map,U n,U stride,D version){
 return loader_pages_owned(map,n,stride,version,BLADE_MAP_CAP,BLADE_SURVEY_END);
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
#ifdef BLADE_ACPI_SNAPSHOT
 B uuid[16];
#endif
 const W *status=L"Staged, RNG unavailable";
 if(locate(&id,0,(void**)&rng)||!rng||!rng->get||rng->get(rng,0,64,seed))goto done;
 D any=0;
 for(D j=0;j<64;j++)any|=seed[j];
 Tree t={tree,0,4096,0,0};
#ifdef BLADE_ACPI_SNAPSHOT
 t.rsdp=platform_rsdp; // checked again by make_acpi_snapshot below
 if(system_id(s,uuid))t.id=uuid;
#endif
#ifdef BLADE_SYSTEM
 const BladeIdentity root={ROOT_VOLUME,ROOT_PARTITION};
 if(!any||!make_tree(&t,seed,64,&root,hz))goto done;
#else
 if(!any||!diagnostic_tree(&t,seed,hz))goto done;
#endif
 U (*getmap)(U*,B*,U*,U*,D*)=s->slot[4];
 U n=BLADE_MAP_CAP,key=0,stride=0; D version=0;
 status=L"Staged, memory map rejected";
 if(getmap(&n,map,&key,&stride,&version)||!owned(map,n,stride,version))goto done;
 Rehearsal r={.args=PAYLOAD_END+8192,.tree=PAYLOAD_END+12288,.map=PAYLOAD_END+16384,
   .system=platform.system,.kernel=0x200000,.end=PHYSFREE,.payload_end=PAYLOAD_END,
   .kc_header=BLADE_HEADER,.fb=m->base,.fb_size=m->bytes,.map_size=n,.stride=stride,
   .version=version,.width=i->width,.height=i->height,.pixels=i->stride,.format=i->format};
#ifdef BLADE_ACPI_SNAPSHOT
 status=L"Staged, ACPI handoff snapshot rejected";
 AcpiMap snapshot={map,n,stride};
 r.system=r.tree+ACPI_SNAPSHOT_OFFSET;
 if(t.n>ACPI_SNAPSHOT_OFFSET||
    !make_acpi_snapshot((AcpiSnapshot*)(tree+ACPI_SNAPSHOT_OFFSET),r.system,&snapshot,platform_rsdp))
   goto done;
#endif
 status=L"Staged, boot args rejected";
 if(make_args((boot_args*)args,&r,&t)){
   ((boot_args*)args)->PhysicalMemorySize=bytes;
#ifdef BLADE_ACPI_SNAPSHOT
#ifdef BLADE_COLLECTION_ENTRY
   collection_pending=base;
   status=L"Verified collection and boot arguments ready";
#else
   status=L"Boot args and ACPI snapshot built, no transfer";
#endif
#else
   RuntimeStatus rt=project_runtime(map,n,stride,platform.system,platform.runtime,platform.config,platform.count);
   if(rt==RT_ALIAS)status=L"Boot args built, EFI config pointer exceeds XNU alias";
   else if(rt==RT_COVERAGE)status=L"Boot args built, runtime tables not covered";
   else if(rt!=RT_OK)status=L"Boot args built, runtime layout unsupported";
   else status=L"Boot args and runtime projection built, no transfer";
#endif
 }
done:
 for(D j=0;j<64;j++)((volatile B*)seed)[j]=0;
#ifdef BLADE_COLLECTION_ENTRY
 if(collection_pending==base)return status;
#endif
 for(D j=0;j<4096;j++)((volatile B*)tree)[j]=0;
 return status;
}

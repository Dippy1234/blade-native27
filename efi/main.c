#include "types.h"
static Console *con;
static const W *volatile marker=L"Blade Native 27 | UEFI x64 | diagnostic";
#ifdef BLADE_QUIET
#include "quiet.h"
#else
static void puts16(const W *s){ con->print(con,s); }
#endif
static void number(U x,D radix){
 W buf[22]; int i=21; buf[i]=0;
 do {buf[--i]=L"0123456789ABCDEF"[x%radix];x/=radix;} while(x);
 puts16(buf+i);
}
#ifdef BLADE_VISIBLE
#include "visible.h"
#endif
static int equal(Guid *a,Guid *b){
 for(int i=0;i<16;i++) if(((B*)a)[i]!=((B*)b)[i]) return 0;
 return 1;
}
#ifdef BLADE_SURVEY_END
#include "availability.h"
#endif
#ifdef BLADE_SIZE
#include "acpi.h"
#endif
static D memory(Services *s,U rsdp){
 D cpus=0;
 (void)rsdp;
 U (*map)(U*,B*,U*,U*,D*)=s->slot[4];
 U (*alloc)(D,U,void**)=s->slot[5];
 U (*release)(void*)=s->slot[6];
 U n=0,key=0,stride=0; D version=0;
 if(map(&n,0,&key,&stride,&version)!=0x8000000000000005ULL || n>16777216)goto fail;
 n+=16384;
 U cap=n;
 void *buf=0;
 if(alloc(2,n,&buf))goto fail;
 if(map(&n,buf,&key,&stride,&version)||!n||n>cap||stride<40||(stride&7)||n%stride){
   release(buf);goto fail;
 }
 U pages=0;
 for(U i=0;i<n;i+=stride){
   B *d=(B*)buf+i;
   if(*(D*)d==7)pages+=*(U*)(d+24);
 }
#ifdef BLADE_SURVEY_END
 U first=0;
 int status=version==1?available(buf,n,stride,0x100000,BLADE_SURVEY_END,&first):-1;
#endif
#ifdef BLADE_SIZE
 AcpiMap snapshot={buf,n,stride};
 if(version==1&&rsdp)cpus=blade_processors(&snapshot,rsdp);
#endif
 release(buf);
 puts16(L"Map descriptors ");number(n/stride,10);
 puts16(L"  conventional MiB ");number(pages/256,10);
#ifdef BLADE_SURVEY_END
 puts16(L"\r\nResearch range [0x100000, 0x");number(BLADE_SURVEY_END,16);puts16(L") ");
 if(status<0)puts16(L"invalid map");
 else if(status)puts16(L"free at snapshot");
 else {puts16(L"unavailable at 0x");number(first,16);}
#endif
 return cpus;
fail: puts16(L"Map unavailable");return 0;
}
#ifdef BLADE_PREFLIGHT
#include "preflight.h"
#endif
U efi_main(void *image,System *st){
#ifdef BLADE_COLLECTION_ENTRY
 loader_start=loader_cycles();
#endif
 con=st->out;
 Services *s=st->boot;
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 U (*locate)(Guid*,void*,void**)=s->slot[37];
 Guid gop={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
 Guid acpi={0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0,0x80,0xc7,0x3c,0x88,0x81}};
 Guid old={0xeb9d2d30,0x2d88,0x11d3,{0x9a,0x16,0,0x90,0x27,0x3f,0xc1,0x4d}};
 Guid path={0xbc62157e,0x3e33,0x4fec,{0x99,0x20,0x2d,0x3b,0x36,0xd7,0x50,0xdf}};
 Guid text={0x8b843e20,0x8132,0x4852,{0x90,0xcc,0x55,0x1a,0x4e,0x4a,0x7f,0x1c}};
#ifdef BLADE_QUIET
 diagnose=wants_text(s,image);
#endif
 puts16(marker);puts16(L"\r\nGOP ");
 Gop *g=0;
#ifdef BLADE_VISIBLE
 // Prefer the display used by the firmware menu on multi-GPU systems.
 if(st->outHandle&&handle(st->outHandle,&gop,(void**)&g))g=0;
#endif
 if((g||!locate(&gop,0,(void**)&g))&&g&&g->mode&&g->mode->info){
   Info *i=g->mode->info;
   number(g->mode->index,10);puts16(L"  ");number(i->width,10);puts16(L"x");number(i->height,10);
   puts16(L" format ");number(i->format,10);
 }else {g=0;puts16(L"unavailable");}
#ifdef BLADE_QUIET
 if(!diagnose)logo(g);
#endif
 U rsdp=0;
 int found=0;
 for(U i=0;i<st->count;i++){
   Config *c=st->config+i;
   if(c->table&&!rsdp&&equal(&c->id,&acpi))rsdp=(U)c->table;
   if(c->table&&(equal(&c->id,&acpi)||equal(&c->id,&old)))found=1;
 }
 puts16(L"\r\n");
 D cpus=memory(s,rsdp);
 (void)cpus;
 puts16(found?L"\r\nACPI present":L"\r\nACPI unavailable");
 puts16(L"\r\nLoaded image path ");
 typedef struct { void *node; W *(*convert)(void*,B,B); } Text;
 Text *t=0; void *p=0; W *str=0;
 if(!handle(image,&path,&p)&&p&&!locate(&text,0,(void**)&t)&&t)
   str=t->convert(p,0,0);
 puts16(str?str:L"unavailable");
 if(str)((U(*)(void*))s->slot[6])(str);
#ifdef BLADE_PREFLIGHT
#ifdef BLADE_SIZE
 puts16(L"\r\nCPU ");puts16(survey_cpu());
 if(!system_crc(st)){puts16(L"\r\nEFI system table CRC rejected");cpus=0;}
 puts16(L"\r\nXNU enabled LAPIC count ");number(cpus,10);
 platform=(Platform){(U)st,g?g->mode:0,cpus!=0,(U)st->runtime,(U)st->config,st->count};
#ifdef BLADE_ACPI_SNAPSHOT
 platform_rsdp=rsdp;
#endif
#endif
 puts16(L"\r\n");puts16(preflight(s,image));
#ifdef BLADE_COLLECTION_ENTRY
 start_collection(st,image);
#endif
#endif
#ifdef BLADE_QUIET
 if(!diagnose)return 1;                 // back in the start-up menu, which says that it did not start
#endif
#ifdef BLADE_VISIBLE
 visible_wait(st,g);
#endif
 puts16(L"\r\nReturning to firmware\r\n");
 return 0;
}

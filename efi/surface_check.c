// Surface check: READ ONLY on the machine. Started from the BLADE stick on the Surface Laptop Studio, it looks at what the
// Blade loader checks (processor and its clock leaves, the low memory the kernel collection needs, every PCI device with its
// address, the screen, the ACPI tables, which USB controller it was started from) and writes it to \SURFACE-CHECK.TXT on the
// stick it was started from. The only write is that file. No device is touched, nothing is started, then back to firmware.
#include "types.h"
typedef struct File File;
struct File {
 U rev;
 U (*open)(File*,File**,const W*,U,U);
 U (*close)(File*);
 U (*del)(File*);
 U (*read)(File*,U*,void*);
 U (*write)(File*,U*,void*);
 U (*getpos)(File*,U*);
 U (*seek)(File*,U);
 void *getinfo,*setinfo;
 U (*flush)(File*);
};
typedef struct Filesystem {U rev; U (*root)(struct Filesystem*,File**);} Filesystem;
typedef struct {D rev; void *parent,*system,*device; void *path;} Loaded;
typedef struct BladePci {
 void *poll_mem,*poll_io,*mem[2],*io[2];
 U (*read)(struct BladePci*,D,D,U,void*);
 void *write,*copy,*map,*unmap,*alloc,*free,*flush;
 U (*location)(struct BladePci*,U*,U*,U*,U*);
} BladePci;
typedef struct { W scan,unicode; } Key;
typedef struct { void *reset; U (*read)(void *,Key *); } Input;
_Static_assert(__builtin_offsetof(Loaded,device)==24,"LoadedImage.DeviceHandle");
_Static_assert(__builtin_offsetof(BladePci,location)==112,"GetLocation");

// The collection range the Blade loader asks for: [1 MiB, this) must be free memory.
#define SURVEY_END 0x8e03000ULL

static Console *con;
static char text[65536];
static U used;

static void say(const char *s){
 W line[256];
 while(*s){
   D n=0;
   while(*s&&n<250){
     if(*s=='\n'){line[n++]='\r';}
     if(used<sizeof(text)-1)text[used++]=*s;
     line[n++]=(W)(B)*s++;
   }
   line[n]=0;
   con->print(con,line);
 }
}
static void num(U x,D radix){
 char buf[24]; int i=23; buf[i]=0;
 do {buf[--i]="0123456789abcdef"[x%radix];x/=radix;} while(x);
 if(radix==16){buf[--i]='x';buf[--i]='0';}
 say(buf+i);
}
static void hex2(U x,int digits){
 char buf[17]; buf[digits]=0;
 for(int i=digits-1;i>=0;i--){buf[i]="0123456789abcdef"[x&15];x>>=4;}
 say(buf);
}
static int same(const void *a,const void *b,D n){
 for(D i=0;i<n;i++)if(((const B*)a)[i]!=((const B*)b)[i])return 0;
 return 1;
}
static void cpuid(D leaf,D sub,D r[4]){
 __asm__ volatile("cpuid":"=a"(r[0]),"=b"(r[1]),"=c"(r[2]),"=d"(r[3]):"a"(leaf),"c"(sub));
}

static void processor(void){
 D r[4],brand[13]={0};
 cpuid(0,0,r);
 D top=r[0];
 cpuid(1,0,r);
 say("\n== Processor\nsignature ");num(r[0],16);
 say("  family ");num(((r[0]>>8)&15)+((r[0]>>20)&255),10);
 say("  model ");num(((r[0]>>4)&15)|((r[0]>>12)&0xf0),16);
 say("  stepping ");num(r[0]&15,10);
 say("\nleaf 1 ecx ");num(r[2],16);say(" edx ");num(r[3],16);
 cpuid(0x80000000,0,r);
 if(r[0]>=0x80000004){
   for(D i=0;i<3;i++)cpuid(0x80000002+i,0,brand+4*i);
   say("\nname ");say((const char*)brand);
 }
 if(top>=0x15){cpuid(0x15,0,r);say("\nleaf 15 (clock) denominator ");num(r[0],10);say(" numerator ");num(r[1],10);say(" crystal Hz ");num(r[2],10);}
 if(top>=0x16){cpuid(0x16,0,r);say("\nleaf 16 base MHz ");num(r[0]&0xffff,10);say(" max MHz ");num(r[1]&0xffff,10);say(" bus MHz ");num(r[2]&0xffff,10);}
 if(top>=7){cpuid(7,0,r);say("\nleaf 7 ebx ");num(r[1],16);say(" ecx ");num(r[2],16);say(" edx ");num(r[3],16);}
 if(top>=6){cpuid(6,0,r);say("\nleaf 6 eax ");num(r[0],16);}
 say("\nleaves up to ");num(top,16);
}

static void memory(Services *s){
 U (*map)(U*,B*,U*,U*,D*)=s->slot[4];
 U (*alloc)(D,U,void**)=s->slot[5];
 U (*release)(void*)=s->slot[6];
 U n=0,key=0,stride=0; D version=0;
 say("\n\n== Memory");
 if(map(&n,0,&key,&stride,&version)!=0x8000000000000005ULL||n>16777216){say("\nmap unavailable");return;}
 n+=16384;
 U cap=n; B *buf=0;
 if(alloc(2,n,(void**)&buf)){say("\nno room for the map");return;}
 if(map(&n,buf,&key,&stride,&version)||!n||n>cap||stride<40||(stride&7)||n%stride){release(buf);say("\nmap unreadable");return;}
 U pages=0,first=SURVEY_END,top=0;
 for(U i=0;i<n;i+=stride){
   B *d=buf+i;
   D type=*(D*)d; U base=*(U*)(d+8),count=*(U*)(d+24),end=base+(count<<12);
   if(type==7)pages+=count;
   if(end>top&&(type==7||type<=6))top=end;
   if(base<SURVEY_END&&end>0x100000&&type!=7&&base<first)first=base<0x100000?0x100000:base;
 }
 say("\ndescriptors ");num(n/stride,10);say("  free MiB ");num(pages/256,10);say("  top of RAM ");num(top,16);
 say("\nrange [0x100000, ");num(SURVEY_END,16);say(") ");
 if(first==SURVEY_END)say("FREE (like the Blade)");else {say("NOT free from ");num(first,16);}
 say("\nbelow 512 MiB, every piece (type base pages attributes):");
 for(U i=0;i<n;i+=stride){
   B *d=buf+i;
   U base=*(U*)(d+8);
   if(base>=(512ULL<<20))continue;
   say("\n  ");num(*(D*)d,10);say(" ");num(base,16);say(" ");num(*(U*)(d+24),10);say(" ");num(*(U*)(d+32),16);
 }
 release(buf);
}

static void pci(Services *s){
 Guid id={0x4cf5b200,0x68b8,0x4ca5,{0x9e,0xec,0xb2,0x3e,0x3f,0x50,2,0x9a}};
 U (*list)(D,Guid*,void*,U*,void***)=s->slot[36];
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 U (*release)(void*)=s->slot[6];
 U n=0; void **items=0;
 say("\n\n== PCI (bus:dev.fn address vendor:device class command header subsystem)");
 if(list(2,&id,0,&n,&items)||!items){say("\nnone listed");return;}
 for(U j=0;j<n;j++){
   BladePci *p=0; U seg=0,bus=0,dev=0,fn=0; D h[4]={0},sub=0;
   if(handle(items[j],&id,(void**)&p)||!p||p->location(p,&seg,&bus,&dev,&fn)||p->read(p,2,0,4,h))continue;
   p->read(p,2,0x2c,1,&sub);
   say("\n  ");hex2(bus,2);say(":");hex2(dev,2);say(".");num(fn,10);
   say("  ");num((bus<<8)|(dev<<3)|fn,16);
   say("  ");hex2(h[0]&0xffff,4);say(":");hex2(h[0]>>16,4);
   say("  ");hex2(h[2]>>8,6);
   say("  ");hex2(h[1]&0xffff,4);
   say(h[1]&4?" master":"       ");
   say("  ");hex2((h[3]>>16)&0x7f,2);
   say("  ");hex2(sub,8);
 }
 say("\ncount ");num(n,10);
 release(items);
}

static void acpi(System *st){
 Guid g20={0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0,0x80,0xc7,0x3c,0x88,0x81}};
 B *rsdp=0;
 for(U i=0;i<st->count;i++)if(same(&st->config[i].id,&g20,16))rsdp=st->config[i].table;
 say("\n\n== ACPI (signature length OEM table id)");
 if(!rsdp||!same(rsdp,"RSD PTR ",8)||rsdp[15]<2){say("\nno ACPI 2.0 table");return;}
 B *x=(B*)*(U*)(rsdp+24);
 if(!x||!same(x,"XSDT",4)){say("\nno XSDT");return;}
 D len=*(D*)(x+4);
 for(D at=36;at+8<=len;at+=8){
   B *t=(B*)*(U*)(x+at);
   if(!t)continue;
   char sig[5]={(char)t[0],(char)t[1],(char)t[2],(char)t[3],0},oem[7]={0},tid[9]={0};
   for(int k=0;k<6;k++)oem[k]=(char)(t[10+k]>=32&&t[10+k]<127?t[10+k]:'.');
   for(int k=0;k<8;k++)tid[k]=(char)(t[16+k]>=32&&t[16+k]<127?t[16+k]:'.');
   say("\n  ");say(sig);say(" ");num(*(D*)(t+4),10);say(" ");say(oem);say(" ");say(tid);
   if(same(sig,"FACP",4)){
     B *d=(B*)(U)*(D*)(t+40);
     if(*(D*)(t+4)>=148&&*(U*)(t+140))d=(B*)*(U*)(t+140);
     if(d&&same(d,"DSDT",4)){say("\n  DSDT ");num(*(D*)(d+4),10);}
   }
 }
}

static void screen(Services *s){
 Guid gop={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
 U (*locate)(Guid*,void*,void**)=s->slot[37];
 Gop *g=0;
 say("\n\n== Screen");
 if(locate(&gop,0,(void**)&g)||!g||!g->mode||!g->mode->info){say("\nno GOP");return;}
 Info *i=g->mode->info;
 say("\nmode ");num(g->mode->index,10);say(" of ");num(g->mode->max,10);say(": ");num(i->width,10);say("x");num(i->height,10);
 say(" format ");num(i->format,10);say(" pixels per row ");num(i->stride,10);
 say("\nframebuffer ");num(g->mode->base,16);say(" bytes ");num(g->mode->bytes,10);
}

static void origin(Services *s,void *image,Loaded **li){
 Guid loaded={0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0,0xa0,0xc9,0x69,0x72,0x3b}};
 Guid path={0x09576e91,0x6d3f,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 Guid text={0x8b843e20,0x8132,0x4852,{0x90,0xcc,0x55,0x1a,0x4e,0x4a,0x7f,0x1c}};
 typedef struct { void *node; W *(*convert)(void*,B,B); } Text;
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 U (*locate)(Guid*,void*,void**)=s->slot[37];
 Text *t=0; void *p=0; W *str=0;
 say("\n\n== Started from\n");
 if(handle(image,&loaded,(void**)li)||!*li||!(*li)->device){say("unknown");return;}
 if(!handle((*li)->device,&path,&p)&&p&&!locate(&text,0,(void**)&t)&&t)str=t->convert(p,0,0);
 if(!str){say("unknown");return;}
 char line[256]; D k=0;
 while(str[k]&&k<255){line[k]=(char)(str[k]<127?str[k]:'?');k++;}
 line[k]=0; say(line);
 ((U(*)(void*))s->slot[6])(str);
}

static const char *save(Services *s,Loaded *li){
 Guid fs={0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 Filesystem *vol=0; File *root=0,*f=0;
 if(!li||handle(li->device,&fs,(void**)&vol)||!vol||vol->root(vol,&root)||!root)return "no file system";
 if(!root->open(root,&f,L"\\SURFACE-CHECK.TXT",3,0)&&f)f->del(f);
 f=0;
 const char *answer="could not make the file";
 if(!root->open(root,&f,L"\\SURFACE-CHECK.TXT",0x8000000000000003ULL,0)&&f){
   U n=used;
   answer=f->write(f,&n,text)||n!=used?"write failed":f->flush(f)?"flush failed":"saved";
   f->close(f);
 }
 root->close(root);
 return answer;
}

U efi_main(void *image,System *st){
 con=st->out;
 Services *s=st->boot;
 ((U(*)(U,U,U,void*))s->slot[29])(0,0,0,0);     // no firmware watchdog
 say("Blade Native 27: Surface check. Read only; the one write is SURFACE-CHECK.TXT on this stick.\n");
 say("vendor: ");
 { char v[64]; D k=0; while(st->vendor&&st->vendor[k]&&k<63){v[k]=(char)(st->vendor[k]<127?st->vendor[k]:'?');k++;} v[k]=0; say(v); }
 say("  revision ");num(st->rev,16);
 Loaded *li=0;
 processor();
 memory(s);
 screen(s);
 origin(s,image,&li);
 pci(s);
 acpi(st);
 say("\n\n");
 const char *result=save(s,li);
 say("SURFACE-CHECK.TXT ");say(result);
 say("\nDone. Take a photo of this screen too. Esc, or wait 60 seconds, to go back.\n");
 U (*stall)(U)=s->slot[28];
 Input *in=st->in;
 for(D tick=0;tick<600;tick++){
   Key k={0};
   if(stall(100000))break;
   if(tick>20&&in&&in->read&&!in->read(in,&k)&&(k.scan==0x17||k.unicode==27))break;
 }
 return 0;
}

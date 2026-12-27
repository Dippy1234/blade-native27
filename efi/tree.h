#pragma once
typedef struct {uint8_t *data; uint32_t n,limit; uint64_t rsdp; const uint8_t *id;} Tree;
static int append(Tree *t,const void *p,uint32_t n){
 if(t->n>t->limit||n>t->limit-t->n)return 0;
 for(uint32_t i=0;i<n;i++)t->data[t->n++]=((const uint8_t*)p)[i];
 return 1;
}
static int prop(Tree *t,const char *key,const void *p,uint32_t n){
 uint32_t pad=0,i=0;
 while(i<32&&key[i])i++;
 if(!i||i==32||!append(t,key,i))return 0;
 for(;i<32;i++)if(!append(t,&pad,1))return 0;
 return append(t,&n,4)&&append(t,p,n)&&append(t,&pad,(-n)&3);
}
static int node(Tree *t,const char *name,uint32_t props,uint32_t children){
 uint32_t n=0;
 while(name[n])n++;
 return append(t,&props,4)&&append(t,&children,4)&&prop(t,"name",name,n+1);
}
// AppleACPIPlatform finds the RSDP only through this node, as boot.efi publishes it.
static int acpi_tree(Tree *t){
 return !t->rsdp||(node(t,"configuration-table",1,1)&&
        node(t,"8868E871-E4F1-11D3-BC22-0080C73C8881",2,0)&&prop(t,"table",&t->rsdp,8));
}
// Gives the kernel an IODTNVRAM object. It stays in RAM: no controller is ever registered.
static int options_tree(Tree *t){return !t->rsdp||node(t,"options",1,0);}
// XNU derives IOPlatformUUID from this. Without it macOS cannot mount its Data volume.
static int id_tree(Tree *t){return !t->id||prop(t,"system-id",t->id,16);}
// The cycle counter (0 at power-on) when the loader began, and now: "blade-loader" in ioreg tells firmware time from loader time.
static uint64_t loader_start;
static inline uint64_t loader_cycles(void){uint32_t lo,hi;__asm__ volatile("rdtsc":"=a"(lo),"=d"(hi));return((uint64_t)hi<<32)|lo;}
static int clock_tree(Tree *t,uint64_t hz){
#ifdef BLADE_CLOCK
 uint32_t lo,hi;
 __asm__ volatile("lfence; rdtsc" : "=a"(lo),"=d"(hi) :: "memory");
 uint64_t initial=((uint64_t)hi<<32)|lo;
 // The clock probe accepts only this CPUID.15H profile. Keeping the
 // ratio between the two 64-bit values aligns both for EFI_get_frequency.
 uint32_t ratio[2]={2,120};
 return hz==38400000&&initial&&node(t,"efi",1,t->rsdp?2:1)&&node(t,"platform",t->id?5:4,0)&&
        prop(t,"ARTFrequency",&hz,8)&&prop(t,"blade-cpuid-ratio",ratio,8)&&
        prop(t,"InitialTSC",&initial,8)&&id_tree(t)&&acpi_tree(t);
#else
 uint64_t stamps[2]={loader_start,loader_cycles()};
 return hz==38400000&&node(t,"efi",1,t->rsdp?2:1)&&node(t,"platform",(t->id?3:2)+(loader_start!=0),0)&&prop(t,"ARTFrequency",&hz,sizeof(hz))&&
        (!loader_start||prop(t,"blade-loader",stamps,sizeof(stamps)))&&id_tree(t)&&acpi_tree(t);
#endif
}
static inline int diagnostic_tree(Tree *t,const uint8_t *seed,uint64_t hz){
 if(!seed||t->n)return 0;
 uint8_t any=0;
 for(unsigned i=0;i<64;i++)any|=seed[i];
 return any&&node(t,"/",2,t->rsdp?3:2)&&prop(t,"compatible","ACPI",5)&&node(t,"chosen",2,1)&&
        prop(t,"random-seed",seed,64)&&node(t,"memory-map",1,0)&&clock_tree(t,hz)&&options_tree(t);
}

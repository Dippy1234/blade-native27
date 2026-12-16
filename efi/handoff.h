// Freestanding builders for an offline Intel handoff rehearsal. No firmware calls.
#include <pexpert/i386/boot.h>
#include "../rootprobe/identity.h"
#include "art.h"
typedef struct {
 uint64_t args, map, tree, system, kernel, end, fb, fb_size, kc_header;
 uint64_t payload_end,art;
 uint32_t map_size, stride, version, width, height, pixels, format;
} Rehearsal;
typedef struct {uint8_t *data; uint32_t n,limit;} Tree;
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
static int clock_tree(Tree *t,uint64_t hz){
 return hz==38400000&&node(t,"efi",1,1)&&node(t,"platform",2,0)&&prop(t,"ARTFrequency",&hz,sizeof(hz));
}
#if !defined(BLADE_SIZE) || defined(BLADE_SYSTEM)
static int make_tree(Tree *t,const uint8_t *seed,uint32_t length,const BladeIdentity *id,uint64_t hz){
 if(!blade_identity_valid(id)||!seed||length!=64||t->n)return 0;
 uint8_t any=0;
 for(uint32_t i=0;i<length;i++)any|=seed[i];
 return any&&node(t,"/",2,2)&&prop(t,"compatible","ACPI",5)&&node(t,"chosen",4,1)&&
        prop(t,"blade-volume-uuid",id->volume,37)&&prop(t,"blade-partition-uuid",id->partition,37)&&
        prop(t,"random-seed",seed,length)&&node(t,"memory-map",1,0)&&clock_tree(t,hz);
}
#endif
static int low(uint64_t base,uint64_t length){
 return base&&!(base&4095)&&base<0x100000000ULL&&length&&length<=0x100000000ULL-base;
}
static int make_args(boot_args *out,const Rehearsal *r,const Tree *t){
 if(!low(r->args,sizeof(*out))||!low(r->map,r->map_size)||!low(r->tree,t->n)||
    !low(r->kernel,r->end-r->kernel)||r->end>=0x100000000ULL||(r->end&4095)||
    r->kernel!=0x200000||!r->system||r->system>0xffffffff||r->version!=1||
    r->stride<sizeof(EfiMemoryRange)||r->stride>4096||(r->stride&7)||r->map_size%r->stride||
    !r->fb||!r->width||!r->height||r->pixels<r->width||r->pixels>0x3fffffff||
    r->format!=1||r->fb_size>~(uint64_t)0-r->fb||4ULL*r->pixels*r->height>r->fb_size)return 0;
 uint64_t payload=r->payload_end?r->payload_end:r->end;
 if(payload<=r->kernel||payload>r->end||(payload&4095))return 0;
 if(r->payload_end&&(r->args!=payload+8192||r->tree!=r->args+4096||
    r->map!=r->tree+4096||t->n>4096||r->map+r->map_size>r->end))return 0;
 uint64_t addr[]={r->args,r->tree,r->map,0x100000,r->system,r->fb};
 uint64_t size[]={sizeof(*out),t->n,r->map_size,payload-0x100000,120,r->fb_size};
 for(unsigned i=0;i<6;i++)for(unsigned j=0;j<i;j++)
   if(addr[i]<addr[j]+size[j]&&addr[j]<addr[i]+size[i])return 0;
 for(uint32_t i=0;i<sizeof(*out);i++)((volatile uint8_t*)out)[i]=0;
 out->Revision=kBootArgsRevision1;out->Version=kBootArgsVersion;out->efiMode=kBootArgsEfiMode64;
 out->CommandLine[0]='-';out->CommandLine[1]='v';
 out->MemoryMap=r->map;out->MemoryMapSize=r->map_size;
 out->MemoryMapDescriptorSize=r->stride;out->MemoryMapDescriptorVersion=r->version;
 out->deviceTreeP=r->tree;out->deviceTreeLength=t->n;
 out->kaddr=r->kernel;out->ksize=r->end-r->kernel;out->efiSystemTable=r->system;
 out->Video.v_display=GRAPHICS_MODE;out->Video.v_rowBytes=4*r->pixels;
 out->Video.v_width=r->width;out->Video.v_height=r->height;
 out->Video.v_depth=32;out->Video.v_baseAddr=r->fb;
 if(r->kc_header&&((r->kc_header&4095)||r->kc_header<r->kernel||r->kc_header>payload-4096))return 0;
 out->KC_hdrs_vaddr=r->kc_header;
 return 1;
}

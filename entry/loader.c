// Deliberately separate from the returning diagnostics and fallback builds.
#include "../efi/types.h"
#include "../efi/owned.h"
#include "../efi/entry_state.h"
#include <pexpert/i386/boot.h>
#if !defined(BLADE_RETURN_ONLY) || defined(BLADE_PCI_TEST)
#include "pci.h"
#endif

#ifdef BLADE_PLATFORM
#include "../efi/tree.h"
#include "../efi/art.h"
#include "platform.h"
#define TREE_BYTES 4096
#else
#define TREE_BYTES 0
#endif
#ifdef BLADE_MAPS
#include "maps.h"
#include "../efi/installed.h"
#define TABLE_BYTES (BLADE_MAP_PAGES*4096)
#elif defined(BLADE_TABLES)
#define TABLE_BYTES (506*4096)
#else
#define TABLE_BYTES 0
#endif
enum { START=0x100000, MAP_BYTES=256*1024, EXTRA=8192+4096+MAP_BYTES+TREE_BYTES+TABLE_BYTES };
#define INVALID_KEY 0x8000000000000002ULL
_Static_assert(sizeof(boot_args)==4096,"Intel boot_args");
_Static_assert(PAYLOAD_BYTES>=0x100000 && PAYLOAD_BYTES%4096==0 && START+PAYLOAD_BYTES+EXTRA<0xffffffff,"low pages");
extern const B blade_payload[PAYLOAD_BYTES];
static const B *volatile payload=blade_payload;
#ifdef BLADE_MAPPING_TEST
#include "identity.h"
U efi_main(void *,System *);
#endif
#ifndef BLADE_RETURN_ONLY
#include "early_gates.h"
#ifndef BLADE_MOCK_WALK
#include "identity.h"
#endif
extern void blade_transition(D args,D entry,U top);
typedef struct { W scan,unicode; } Key;
typedef struct { void *reset; U (*read)(void *,Key *); void *event; } Input;

static int confirm(System *st){
    Input *in=st->in;
    U (*wait)(U,void **,U *)=st->boot->slot[9];
    if(!in || !in->read || !in->event || !wait || !st->out)return 0;
    if(st->out->print(st->out,L"Blade entry test. Kernel will HALT. Type HALT to proceed, any other key cancels.\r\n"))return 0;
    for(const W *p=L"HALT";*p;p++){
        Key key;
        U index;
        if(wait(1,&in->event,&index) || index || in->read(in,&key) || key.unicode!=*p)return 0;
    }
    return 1;
}

#endif
static int video(Mode *m,boot_args *a){
    if(!m || !m->info || m->size<sizeof(Info))return 0;
    Info *i=m->info;
    if(i->format!=1 || i->stride>8192 || i->stride<i->width ||
       i->width<256 || i->height<40 || m->bytes<4ULL*i->stride*i->height ||
       (m->base<(1ULL<<32) && m->base+160ULL*i->stride>(1ULL<<32)) ||
       m->base<START+PAYLOAD_BYTES+EXTRA || (m->base&3) ||
       m->base>=(1ULL<<46) || m->bytes>(1ULL<<46)-m->base)return 0;
#ifdef BLADE_SWITCH
    if(m->base<BLADE_MAPPED)return 0;
#endif
    a->Revision=kBootArgsRevision1;
    a->Version=kBootArgsVersion;
    a->kaddr=0x200000;
    a->ksize=START+PAYLOAD_BYTES+EXTRA-TABLE_BYTES-a->kaddr;
    a->efiMode=kBootArgsEfiMode64;
    a->Video.v_display=GRAPHICS_MODE;
    a->Video.v_baseAddr=m->base;
    a->Video.v_width=i->width;
    a->Video.v_height=i->height;
    a->Video.v_rowBytes=i->stride*4;
    a->Video.v_depth=32;
    return 1;
}

enum Result { CANCEL, EXITED, STOP, TREE_FAILED, RAM_FAILED, VERIFIED, COPY_FAILED, BAD_MAPPING };
static enum Result leave(Services *s,void *image,boot_args *args){
    U (*map)(U*,B*,U*,U*,D*)=s->slot[4];
#ifdef BLADE_RETURN_ONLY
    (void)image;
#else
    U (*finish)(void*,U)=s->slot[26];
#endif
    for(int attempt=0;attempt<2;attempt++){
        U n=MAP_BYTES,key=0,stride=0;
        D version=0;
        if(map(&n,(B*)(args+1),&key,&stride,&version) ||
           !loader_pages_owned((B*)(args+1),n,stride,version,MAP_BYTES,START+PAYLOAD_BYTES+EXTRA))
            return attempt ? STOP : CANCEL;
        args->MemoryMap=START+PAYLOAD_BYTES+12288;
        args->MemoryMapSize=n;
        args->MemoryMapDescriptorSize=stride;
        args->MemoryMapDescriptorVersion=version;
#ifdef BLADE_RETURN_ONLY
#ifdef BLADE_MAPPING_TEST
        // Check our own executable span. The entry probe must recheck its actual stub.
        if(!check_translation((const B*)(args+1),n,stride,(U)efi_main,
                              START+PAYLOAD_BYTES+8192))return BAD_MAPPING;
#endif
        return VERIFIED;
#else
        if(!check_translation((const B*)(args+1),n,stride,(U)blade_transition,
                              START+PAYLOAD_BYTES+8192))
            return attempt ? STOP : BAD_MAPPING;
        U status=finish(image,key);
        if(!status)return EXITED;
        if(status!=INVALID_KEY)return STOP;
#endif
    }
    return STOP;
}

static enum Result stage(Services *s,void *image,Mode *mode,B *dst,U hz){
    const B *src=payload;
    boot_args *a=(boot_args*)(dst+PAYLOAD_BYTES+8192);
    for(U i=PAYLOAD_BYTES;i<PAYLOAD_BYTES+EXTRA;i++)dst[i]=0;
    if(!video(mode,a))return CANCEL;
#ifndef BLADE_RETURN_ONLY
    W cs;
#ifdef BLADE_MOCK_WALK
    cs=0x38;
#else
    __asm__ volatile("mov %%cs,%0":"=r"(cs));
#endif
    if(!early_gates(dst+PAYLOAD_BYTES,START+PAYLOAD_BYTES,
                    (D)(U)blade_transition+BLADE_STOP_OFFSET,cs))return CANCEL;
#endif
#ifdef BLADE_PLATFORM
#ifdef BLADE_MAPS
    a->PhysicalMemorySize=installed(s);
    if(a->PhysicalMemorySize!=BLADE_INSTALLED)return RAM_FAILED;
#endif
    if(!prepare_platform(s,a,hz))return TREE_FAILED;
#else
    (void)hz;
#endif
    for(U i=0;i<PAYLOAD_BYTES;i++)dst[i]=src[i];
    for(U i=0;i<PAYLOAD_BYTES;i++)
        if(((volatile B*)dst)[i]!=src[i])return COPY_FAILED;
    return leave(s,image,a);
}

#ifdef BLADE_RETURN_ONLY
#include "return_only.h"
#else
// Follow the same console-first GOP selection used for physical staging.
static Gop *entry_graphics(System *st,Guid *id){
    U (*handle)(void*,Guid*,void**)=st->boot->slot[16];
    U (*locate)(Guid*,void*,void**)=st->boot->slot[37];
    Gop *g=0;
    if(st->outHandle && !handle(st->outHandle,id,(void**)&g) && g)return g;
    g=0;
    return locate(id,0,(void**)&g)?0:g;
}

static U reject(System *st,const W *reason){
    if(st->out)st->out->print(st->out,reason);
    return INVALID_KEY;
}

U efi_main(void *image,System *st){
    Services *s=st->boot;
    U (*claim)(D,D,U,U*)=s->slot[2];
    U (*release)(U,U)=s->slot[3];
    Guid id={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
    Gop *g=0;
    U address=START, count=(PAYLOAD_BYTES+EXTRA)/4096;
    const W *cpu=survey_cpu();
    if(cpu!=compatible)return reject(st,cpu);
    if((U)blade_transition>0x100000000ULL-BLADE_STUB_BYTES)
        return reject(st,L"EFI transition above 4 GiB. Cancelled.\r\n");
    g=entry_graphics(st,&id);
    if(!g)return reject(st,L"No graphics output.\r\n");
    if(!confirm(st))return INVALID_KEY;
    PciReport inventory;
    if(!inspect_pci(s,&inventory)||pci_blocked(&inventory))
        return reject(st,L"PCI inventory incomplete, storage present or bus mastering enabled. Cancelled.\r\n");
    U hz=0;
#ifdef BLADE_PLATFORM
    hz=native_art();
    if(!hz)return reject(st,L"Blade CPU clock profile unavailable. Cancelled.\r\n");
#endif
    const W *reason=L"Memory or graphics layout unsupported. Cancelled.\r\n";
    if(claim(2,2,count,&address))
        return reject(st,L"Contiguous memory unavailable at 1 MiB.\r\n");
    if(address!=START)goto cancel;
    enum Result state=stage(s,image,g->mode,(B*)address,hz);
    if(state==BAD_MAPPING){
        reason=L"Transition code or stack mapping unverified. Cancelled.\r\n";
        goto cancel;
    }
    if(state==COPY_FAILED){
        reason=L"XNU RAM readback failed. Cancelled.\r\n";
        goto cancel;
    }
    if(state==RAM_FAILED){
        reason=L"Expected 64 GiB installed RAM from SMBIOS. Cancelled.\r\n";
        goto cancel;
    }
    if(state==TREE_FAILED){
        reason=L"Firmware RNG or device tree unavailable. Cancelled.\r\n";
        goto cancel;
    }
    if(state==CANCEL)goto cancel;
    U top=address+PAYLOAD_BYTES+8192;
    if(state==EXITED)blade_transition((D)top,PSTART,top);
    // A failed first exit may already have partially shut down firmware.
    for(;;)__asm__ volatile("cli; hlt");
cancel:
#ifdef BLADE_PLATFORM
    if(address==START)wipe_seed_page((B*)(address+PAYLOAD_BYTES+EXTRA-TREE_BYTES-TABLE_BYTES));
#endif
    release(address,count);
    return reject(st,reason);
}
#endif

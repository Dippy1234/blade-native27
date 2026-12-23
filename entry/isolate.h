#pragma once
// Pre-handoff device isolation for the Blade, shared by the returning
// rehearsal and (later) the collection entry. Every change is undone by
// iso_restore() if firmware is still running. Identity is checked by PCI
// address, vendor:device and class before anything is touched.
#include "pci_io.h"

// ISO_QUIESCE: detach the firmware driver if it lets go; bus mastering is turned off either way (the firmware stops at
// ExitBootServices moments later). For the Surface touch controller, whose firmware driver refuses to detach.
enum { ISO_MAX=128, ISO_DETACH=1, ISO_BRIDGE=2, ISO_QUIESCE=3 };
enum { PCI_ATTRIBUTE_ENABLE_OP=2, PCI_ATTRIBUTE_DISABLE_OP=3 };
#define ISO_BM_ATTRIBUTE 0x0400ULL
#define ISO_UNSUPPORTED 0x8000000000000003ULL

typedef struct { D address,id,klass,action; const W *name; } IsoTarget;

#ifdef ISOLATE_QEMU
// OVMF fixture: NVMe behind a root port, a second xHCI and ICH9 AHCI.
static const IsoTarget iso_targets[]={
    {0x100,0x00101b36,0x010802,ISO_DETACH,L"NVMe"},
    {0x008,0x000c1b36,0x060400,ISO_BRIDGE,L"NVMe root port"},
    {0x020,0x000d1b36,0x0c0330,ISO_DETACH,L"second xHCI"},
    {0x0fa,0x29228086,0x010601,ISO_DETACH,L"AHCI"},
};
#define ISO_GPU_ADDRESS 0xffffffffU
#define ISO_PROTECTED_PORT 0x008U
#elif defined(BLADE_SURFACE)
// Surface Laptop Studio (2021), from its own UEFI check screen on 21 December 2026 (efi/surface_check.c).
// The internal 2 TB NVMe holds the owner's macOS 26; the touch controller and the PCH xHCI were bus masters.
static const IsoTarget iso_targets[]={
    {0x100,0x501515b7,0x010802,ISO_DETACH,L"internal NVMe 1:0.0"},
    {0x030,0x9a098086,0x060400,ISO_BRIDGE,L"NVMe root port 0:6.0"},
    {0x0a0,0xa0ed8086,0x0c0330,ISO_DETACH,L"PCH xHCI 0:14.0"},
    {0x068,0x9a138086,0x0c0330,ISO_DETACH,L"Thunderbolt xHCI 0:d.0"},   // the boot controller instead, when the drive is on it
    {0x086,0xa0d08086,0x090100,ISO_QUIESCE,L"touch controller 0:10.6"},
};
#define ISO_GPU_ADDRESS 0x010U
#define ISO_PROTECTED_PORT 0x030U
#else
// Blade RZ09-0409, checked against Linux lspci -n on 17 December 2026.
static const IsoTarget iso_targets[]={
    {0x200,0x50121987,0x010802,ISO_DETACH,L"Arch NVMe 2:0.0"},
    {0x009,0x9a058086,0x060400,ISO_BRIDGE,L"NVMe root port 0:1.1"},
    {0x0a0,0x43ed8086,0x0c0330,ISO_DETACH,L"PCH xHCI 0:14.0"},
    {0x0a8,0x43e88086,0x0c8000,ISO_DETACH,L"I2C 0:15.0"},
};
#define ISO_GPU_ADDRESS 0x010U
#define ISO_PROTECTED_PORT 0x009U
#endif
enum { ISO_TARGETS=sizeof(iso_targets)/sizeof(*iso_targets) };

typedef struct {
    D count,address[ISO_MAX],id[ISO_MAX],klass[ISO_MAX],command[ISO_MAX];
    int complete;
} IsoInventory;

typedef struct {
    void *handle[ISO_TARGETS];
    D saved[ISO_TARGETS];
    B detached[ISO_TARGETS],cleared[ISO_TARGETS],by_config[ISO_TARGETS],had_driver[ISO_TARGETS];
} IsoState;

static Guid iso_pci_guid={0x4cf5b200,0x68b8,0x4ca5,{0x9e,0xec,0xb2,0x3e,0x3f,0x50,2,0x9a}};

static int iso_header(BladePci *p,D *address,D h[3]){
    U seg=~0ULL,bus=~0ULL,dev=~0ULL,fn=~0ULL;
    if(!p||!p->read||!p->location||p->location(p,&seg,&bus,&dev,&fn)||
       seg||bus>255||dev>31||fn>7||p->read(p,2,0,3,h)||
       !(W)h[0]||(W)h[0]==0xffff||(W)h[1]==0xffff)return 0;
    *address=(D)((bus<<8)|(dev<<3)|fn);
    return 1;
}

// Read-only snapshot of every PciIo handle.
static void iso_inventory(Services *s,IsoInventory *r){
    U (*list)(D,Guid*,void*,U*,void***)=s->slot[36];
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*release)(void*)=s->slot[6];
    U n=0;
    void **items=0;
    r->count=0;r->complete=0;
    if(list(2,&iso_pci_guid,0,&n,&items)||!items)return;
    int ok=n&&n<=ISO_MAX;
    for(U j=0;ok&&j<n;j++){
        BladePci *p=0;
        D address,h[3];
        if(handle(items[j],&iso_pci_guid,(void**)&p)||!iso_header(p,&address,h)){ok=0;break;}
        for(D i=0;i<r->count;i++)if(r->address[i]==address)ok=0;
        r->address[r->count]=address;r->id[r->count]=h[0];
        r->klass[r->count]=h[2]>>8;r->command[r->count++]=(W)h[1];
    }
    r->complete=!release(items)&&ok&&r->count==n;
}

// Bus masters that may stay enabled across the handoff.
static int iso_allowed(D address,D klass){
    if(address==0 && (klass>>16)==6 && ((klass>>8)&0xff)==0)return 1;      // host bridge
    if((klass>>8)==0x0604 && address!=ISO_PROTECTED_PORT)return 1;         // other PCIe bridges
    if(address==0xf8 && (klass>>8)==0x0601)return 1;                       // LPC/eSPI bridge 0:1F.0
    if(address==ISO_GPU_ADDRESS && (klass>>16)==3)return 1;                // firmware display
    return 0;
}

static inline int iso_is_target(D address){
    for(D i=0;i<ISO_TARGETS;i++)if(iso_targets[i].address==address)return 1;
    return 0;
}

#ifdef BLADE_SURFACE
// The Surface's NVIDIA chip (RTX 3050 Ti), when it is switched on in the firmware: its graphics, sound and USB-C functions, wherever they sit.
// Not in the list above, because it is not always there. Allowed to be a bus master before the start, never after it (iso_nvidia_off).
static inline int iso_nvidia(D id,D klass){
    D k=klass>>8;
    return (id&0xffff)==0x10de&&((klass>>16)==3||(klass>>16)==4||k==0x0c03||k==0x0c80);
}
#else
static inline int iso_nvidia(D id,D klass){(void)id;(void)klass;return 0;}
#endif

// Before any change: refuse unknown bus masters and any storage controller
// the isolation does not cover. Nothing has been touched if this fails.
// ISO_NO_BOOT_USB: started from the internal drive, so no USB controller is the boot one (all are isolated).
#define ISO_NO_BOOT_USB 0xffffffffU
static inline int iso_preflight_ok(const IsoInventory *r,D boot_usb){
    if(!r->complete||!r->count)return 0;
    if(boot_usb==ISO_NO_BOOT_USB){
        for(D i=0;i<r->count;i++){
            D a=r->address[i],k=r->klass[i];
            if((k>>16)==1&&!iso_is_target(a))return 0;
            if((r->command[i]&4)&&!iso_allowed(a,k)&&!iso_is_target(a)&&!iso_nvidia(r->id[i],k))return 0;
        }
        return 1;
    }
    int boot_seen=0;
    for(D i=0;i<r->count;i++){
        D a=r->address[i],k=r->klass[i];
        if(a==boot_usb){boot_seen=k==0x0c0330;if(!boot_seen)return 0;continue;}
        if((k>>16)==1&&!iso_is_target(a))return 0;
        if((r->command[i]&4)&&!iso_allowed(a,k)&&!iso_is_target(a)&&!iso_nvidia(r->id[i],k))return 0;
    }
    return boot_seen;
}

// After isolation and the boot xHCI stop: only allowlisted bus masters remain.
static inline int iso_handoff_ready(const IsoInventory *r,D boot_usb){
    if(!r->complete||!r->count)return 0;
    for(D i=0;i<r->count;i++){
        D a=r->address[i];
        if(a==boot_usb&&(r->command[i]&4))return 0;
        if((r->command[i]&4)&&!iso_allowed(a,r->klass[i]))return 0;
        if((r->klass[i]>>16)==1&&(r->command[i]&4))return 0;
    }
    return 1;
}

static BladePci *iso_find(Services *s,const IsoTarget *t,void **out,D *command){
    U (*list)(D,Guid*,void*,U*,void***)=s->slot[36];
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*release)(void*)=s->slot[6];
    U n=0;
    void **items=0;
    BladePci *found=0;
    *out=0;
    if(list(2,&iso_pci_guid,0,&n,&items)||!items)return 0;
    for(U j=0;j<n;j++){
        BladePci *p=0;
        D address,h[3];
        if(handle(items[j],&iso_pci_guid,(void**)&p)||!iso_header(p,&address,h)||address!=t->address)continue;
        if(found||h[0]!=t->id||(h[2]>>8)!=t->klass){found=0;*out=0;break;}
        found=p;*out=items[j];*command=(W)h[1];
    }
    if(release(items))return 0;
    return found;
}

static int iso_command(BladePci *p,D *command){
    D address,h[3];
    if(!iso_header(p,&address,h))return 0;
    *command=(W)h[1];
    return 1;
}

// Turn bus mastering off: PciIo first so the bus driver's state stays right,
// a 16-bit config write only if firmware refuses that for the function.
static int iso_bm_off(BladePci *p,B *by_config){
    D command;
    if(!iso_command(p,&command))return 0;
    if(!(command&4))return 1;
    if(!p->attributes||p->attributes(p,PCI_ATTRIBUTE_DISABLE_OP,ISO_BM_ATTRIBUTE,0)||
       !iso_command(p,&command)||(command&4)){
        U (*write)(BladePci*,D,D,U,void*)=(U(*)(BladePci*,D,D,U,void*))p->write;
        W value=(W)(command&~4U);
        if(!write||write(p,1,4,1,&value)||!iso_command(p,&command)||(command&4))return 0;
        *by_config=1;
    }
    return 1;
}

static int iso_bm_on(BladePci *p,int by_config){
    D command;
    if(!iso_command(p,&command))return 0;
    if(command&4)return 1;
    if(by_config||!p->attributes||p->attributes(p,PCI_ATTRIBUTE_ENABLE_OP,ISO_BM_ATTRIBUTE,0)||
       !iso_command(p,&command)||!(command&4)){
        U (*write)(BladePci*,D,D,U,void*)=(U(*)(BladePci*,D,D,U,void*))p->write;
        W value=(W)(command|4U);
        if(!write||write(p,1,4,1,&value)||!iso_command(p,&command)||!(command&4))return 0;
    }
    return 1;
}

// Whether a firmware driver has the function's PciIo open BY_DRIVER.
static int iso_driver_bound(Services *s,void *h){
    typedef struct { void *agent,*controller; D attributes,count; } Opener;
    U (*info)(void*,Guid*,Opener**,U*)=s->slot[34];
    U (*release)(void*)=s->slot[6];
    Opener *entries=0;
    U n=0;
    int bound=0;
    if(!info||info(h,&iso_pci_guid,&entries,&n)||!entries)return 0;
    for(U i=0;i<n;i++)if(entries[i].attributes&0x10)bound=1;
    (void)release(entries);
    return bound;
}

// Apply in list order. Returns ISO_TARGETS on success, else the failing index.
// The caller must call iso_restore() in every case.
#ifdef BLADE_SURFACE
// The Surface's USB-C sockets reach two controllers; a USB 2 stick lands on the PCH xHCI, which then is the boot
// controller: stopped by boot_usb_stop(), not detached here.
static D iso_skip=~0U;
#endif
static D iso_apply(Services *s,IsoState *st){
    U (*disconnect)(void*,void*,void*)=s->slot[31];
    for(D i=0;i<ISO_TARGETS;i++){
        const IsoTarget *t=&iso_targets[i];
#ifdef BLADE_SURFACE
        if(t->address==iso_skip)continue;
        puts16(L"  ");puts16(t->name);puts16(L"\r\n");   // on screen: the last name shown is the step that stopped
#endif
        D command;
        BladePci *p=iso_find(s,t,&st->handle[i],&command);
        if(!p)return i;
        st->saved[i]=command;
        if(t->action==ISO_DETACH){
            st->had_driver[i]=(B)iso_driver_bound(s,st->handle[i]);
            st->detached[i]=1;   // A driver may detach partially even on failure.
            if(disconnect(st->handle[i],0,0)||iso_driver_bound(s,st->handle[i]))return i;
        }else if(t->action==ISO_QUIESCE){
            st->had_driver[i]=(B)iso_driver_bound(s,st->handle[i]);
            st->detached[i]=1;
            (void)disconnect(st->handle[i],0,0);
        }
        st->cleared[i]=1;
        if(!iso_bm_off(p,&st->by_config[i]))return i;
    }
    return ISO_TARGETS;
}

// Undo in reverse order. Returns the number of functions not restored.
static D iso_restore(Services *s,IsoState *st){
    U (*connect)(void*,void**,B*,B)=s->slot[30];
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    D failed=0;
    for(D k=ISO_TARGETS;k-->0;){
        if(!st->handle[k]||(!st->cleared[k]&&!st->detached[k]))continue;
        BladePci *p=0;
        D command;
        if(handle(st->handle[k],&iso_pci_guid,(void**)&p)||!p){failed++;continue;}
        if((st->saved[k]&4)&&!iso_bm_on(p,st->by_config[k]))failed++;
        // Reconnect only what firmware had started; connecting a new driver
        // would change the device state the rehearsal promised to keep.
        if(st->detached[k]&&st->had_driver[k])(void)connect(st->handle[k],0,0,1);
        if(!iso_command(p,&command)||(command&4)!=(st->saved[k]&4))failed++;
        st->cleared[k]=st->detached[k]=0;
    }
    return failed;
}

#ifdef BLADE_SURFACE
enum { ISO_NVIDIA_MOST=8 };
static struct { BladePci *p[ISO_NVIDIA_MOST]; B by_config[ISO_NVIDIA_MOST]; D count; } iso_nv;

// All of them stop reaching into memory. Returns 0 if one does not. The firmware's driver stays: it ends with the firmware, moments later.
static int iso_nvidia_off(Services *s){
    U (*list)(D,Guid*,void*,U*,void***)=s->slot[36];
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*release)(void*)=s->slot[6];
    U n=0;
    void **items=0;
    int ok=1;
    iso_nv.count=0;
    if(list(2,&iso_pci_guid,0,&n,&items)||!items)return 0;
    for(U j=0;j<n;j++){
        BladePci *p=0;
        D address,h[3];
        if(handle(items[j],&iso_pci_guid,(void**)&p)||!iso_header(p,&address,h)||!iso_nvidia(h[0],h[2]>>8)||!(h[1]&4))continue;
        if(iso_nv.count==ISO_NVIDIA_MOST){ok=0;break;}
        iso_nv.p[iso_nv.count]=p;iso_nv.by_config[iso_nv.count]=0;
        if(!iso_bm_off(p,&iso_nv.by_config[iso_nv.count++])){ok=0;break;}
    }
    if(release(items))return 0;
    return ok;
}

static void iso_nvidia_back(void){
    while(iso_nv.count){iso_nv.count--;(void)iso_bm_on(iso_nv.p[iso_nv.count],iso_nv.by_config[iso_nv.count]);}
}

// On screen: what the start stopped for. ready: as iso_handoff_ready sees it, else as iso_preflight_ok does.
static void iso_name(const IsoInventory *r,int ready){
    static const W digit[]=L"0123456789abcdef";
    if(!r->complete)puts16(L"\r\n  the list of devices could not be read");
    for(D i=0;i<r->count;i++){
        D a=r->address[i],k=r->klass[i];
        int master=(r->command[i]&4)&&!iso_allowed(a,k)&&(ready||(!iso_is_target(a)&&!iso_nvidia(r->id[i],k)));
        if(!master&&!((k>>16)==1&&(ready?(r->command[i]&4)!=0:!iso_is_target(a))))continue;
        D v[4]={a,r->id[i],k,r->command[i]};
        puts16(L"\r\n  STOPPED BY address, device, class, command:");
        for(D j=0;j<4;j++){
            W t[10];
            t[0]=L' ';
            for(D d=0;d<8;d++)t[1+d]=digit[v[j]>>(28-4*d)&15];
            t[9]=0;puts16(t);
        }
    }
}
#endif

// Private QEMU-only proof of actual EFI exit into compiled XNU startup probes.
#include "../../efi/types.h"
#include "../../efi/owned.h"
#include "../../efi/entry_state.h"
#include "../../entry/early_gates.h"
#include "../../entry/identity.h"
#include "../../entry/usb_handoff.h"
#include <pexpert/i386/boot.h>
#include "../../entry/boot_exit.h"
#ifdef BLADE_PLATFORM
#include "../../efi/tree.h"
#include "../../entry/platform.h"
#define TREE_BYTES 4096
#else
#define TREE_BYTES 0
#endif
#ifndef VM_TABLE_PAGES
#define VM_TABLE_PAGES 0
#endif

enum {
    LOW_START=0x100000, LOW_END=LOW_START+PAYLOAD_BYTES,
    VM_LIMIT=1<<30, STACK_BYTES=8192, PAGE_TABLES=3*4096,
    SCREEN_BYTES=2560*40*4, SCREEN_PAGES=(SCREEN_BYTES+4095)/4096,
    ARG_REGION=STACK_BYTES+4096+BLADE_MAP_CAPACITY+TREE_BYTES,
    LOW_RESERVATION=ARG_REGION+VM_TABLE_PAGES*4096,
    HIGH_REGION=PAGE_TABLES+SCREEN_PAGES*4096
};
_Static_assert(PAYLOAD_BYTES%4096==0 && LOW_END<=0x3000000,"fixture payload");
_Static_assert(sizeof(boot_args)==4096 && PSTART>=LOW_START && PSTART<LOW_END,"fixture boot page");
extern const B blade_payload[PAYLOAD_BYTES];
extern void blade_transition(D args,D entry,U stack);

static int under_tcg(void){
    D a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
    if(!(c&(1U<<31)))return 0;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x40000000),"c"(0));
    return b==0x54474354 && c==0x43544743 && d==0x47435447;
}

static void trace(const char *s){
    for(;*s;s++)__asm__ volatile("outb %0,$0xe9"::"a"((B)*s));
}

static void trace_number(const char *label,U value){
    char hex[17]={0};
    for(unsigned i=0;i<16;i++){
        hex[15-i]="0123456789abcdef"[value&15];
        value>>=4;
    }
    trace(label);trace(hex);trace("\n");
}

// UEFI gives the loader ownership of conventional and Boot Services memory
// after successful exit. Runtime and ACPI pages remain untouched.
static int reclaimable(const boot_args *args,U page){
    const B *data=(const B*)(U)args->MemoryMap;
    unsigned matches=0;
    int allowed=0;
    for(U i=0;i<args->MemoryMapSize;i+=args->MemoryMapDescriptorSize){
        const U *row=(const U*)(data+i);
        if(page<row[1]||(page-row[1])/4096>=row[3])continue;
        D type=(D)row[0];
        allowed=(type==3||type==4||type==7)&&!(row[4]>>63);
        matches++;
    }
    return matches==1&&allowed;
}

static __attribute__((noreturn)) void halt(void){
    for(;;)__asm__ volatile("cli; hlt");
}

static __attribute__((noreturn)) void stage_after_exit(boot_args *args,U pml4){
    // Keep the fixture and all its working pages above the destination. The
    // new page tables remove any dependency on the reclaimed OVMF mappings.
    __asm__ volatile("cli; mov %0,%%cr3"::"r"(pml4):"memory");
    D skipped=0;
    if(!reclaimable(args,PSTART&~4095ULL)){
        trace("FAIL XNU entry page is reserved\n");
        halt();
    }
    for(U page=LOW_START;page<LOW_END;page+=4096){
        if(!reclaimable(args,page)){
            skipped++;
            continue;
        }
        volatile B *target=(volatile B*)page;
        const B *source=blade_payload+page-LOW_START;
        for(D i=0;i<4096;i++)target[i]=source[i];
        for(D i=0;i<4096;i++)if(target[i]!=source[i]){
            trace("FAIL XNU staging readback\n");
            halt();
        }
    }
    trace_number("Preserved pages in the XNU address range: ",skipped);
    trace("Entering XNU pstart\n");
    blade_transition((D)(U)args,PSTART,(U)args);
    halt();
}

#ifdef BLADE_SWITCH
// The switch probe maps its screen outside the 68 GiB direct map. QEMU supplies
// RAM behind ivshmem BAR 2 at 00:03.0, placed high by OVMF's 64-bit aperture.
static void pci_select(unsigned reg){
    __asm__ volatile("outl %0,%w1"::"a"(0x80000000U|(3U<<11)|reg),"Nd"(0xcf8));
}
static D pci_read(unsigned reg){
    D v;
    pci_select(reg);
    __asm__ volatile("inl %w1,%0":"=a"(v):"Nd"(0xcfc));
    return v;
}
static U high_screen(void){
    if(pci_read(0)!=0x11101af4U)return 0;
    D low=pci_read(0x18),high=pci_read(0x1c);
    if((low&7)!=4)return 0;
    U bar=((U)high<<32)|(low&~15U);
    D command=pci_read(4)|2;
    pci_select(4);
    __asm__ volatile("outw %w0,%w1"::"a"(command),"Nd"(0xcfc));
    return bar>=(68ULL<<30) && (pci_read(4)&2) ? bar : 0;
}
#endif

static void prepare_tables(U pml4){
    U *top=(U*)pml4,*directory=(U*)(pml4+8192);
    top[0]=(pml4+4096)|3;
    top[512]=(pml4+8192)|3;
    for(U i=0;i<512;i++)directory[i]=(i<<21)|0x83;
}

U efi_main(void *image,System *st){
    if(!under_tcg()||survey_cpu()!=compatible)return INVALID_KEY;
    U stack_pointer;
    __asm__ volatile("mov %%rsp,%0":"=r"(stack_pointer));
    if(stack_pointer<LOW_END+4096||stack_pointer>=VM_LIMIT-4096 ||
       (U)efi_main<LOW_END||(U)efi_main>=VM_LIMIT ||
       (U)blade_payload<LOW_END||(U)blade_payload>VM_LIMIT-PAYLOAD_BYTES ||
       (U)blade_transition<LOW_END||(U)blade_transition>VM_LIMIT-BLADE_STUB_BYTES)return INVALID_KEY;
    Services *s=st->boot;
    U address=LOW_END, pml4=VM_LIMIT-1;
    U (*alloc)(D,D,U,U*)=s->slot[2];
    U (*release)(U,U)=s->slot[3];
    if(alloc(2,2,LOW_RESERVATION/4096,&address)){
        trace("FAIL firmware could not reserve the post-image boot arguments\n");
        return INVALID_KEY;
    }
    if(address!=LOW_END || alloc(1,2,HIGH_REGION/4096,&pml4))goto release_args;
    if(pml4<LOW_END+LOW_RESERVATION || pml4>VM_LIMIT-HIGH_REGION)goto cancel;
    for(D i=0;i<LOW_RESERVATION;i++)((volatile B*)address)[i]=0;
    for(D i=0;i<HIGH_REGION;i++)((volatile B*)pml4)[i]=0;

    U stack=address+STACK_BYTES;
    boot_args *args=(boot_args*)stack;
    args->Revision=kBootArgsRevision1;
    args->Version=kBootArgsVersion;
    args->efiMode=kBootArgsEfiMode64;
    args->kaddr=0x200000;
    args->ksize=LOW_END+ARG_REGION-args->kaddr;
#ifdef BLADE_MAPS
    // The isolated XNU probe checks the Blade memory model.
    args->PhysicalMemorySize=64ULL<<30;
#endif
    args->Video.v_display=GRAPHICS_MODE;
    args->Video.v_baseAddr=pml4+PAGE_TABLES;
#ifdef BLADE_SWITCH
    args->Video.v_baseAddr=high_screen();
    if(!args->Video.v_baseAddr){
        trace("FAIL QEMU high screen BAR\n");
        goto cancel;
    }
#endif
    args->Video.v_width=2560;
    args->Video.v_height=40;
    args->Video.v_rowBytes=2560*4;
    args->Video.v_depth=32;
#ifdef BLADE_PLATFORM
    // Match the Blade's expected tree property. This fixture does not test a clock.
    if(!prepare_platform(s,args,38400000)){
        trace("FAIL OVMF RNG or XNU device-tree preparation\n");
        goto cancel;
    }
#endif

    W cs;
    __asm__ volatile("mov %%cs,%0":"=r"(cs));
    if(!early_gates((B*)address,(D)address,(D)(U)blade_transition+BLADE_STOP_OFFSET,cs))goto cancel;
    prepare_tables(pml4);
    BootUsb boot;
    if(!boot_usb_find(s,image,0x000d1b36,&boot)||boot.address!=0x10||
       boot_usb_stop(s,&boot)!=USB_IDLE){
        trace("FAIL QEMU boot USB detach\n");
        boot_usb_resume(s,&boot);
        goto cancel;
    }
    trace_number("Framebuffer: ",args->Video.v_baseAddr);
    enum Result result=leave_firmware(s,image,args,address,address+LOW_RESERVATION,(U)blade_transition,stack,0);
    if(result==EXITED){
        trace("OVMF ExitBootServices succeeded\n");
        stage_after_exit(args,pml4);
    }
    trace("FAIL UEFI firmware exit\n");
    if(result==STOP)halt();
    boot_usb_resume(s,&boot);
cancel:
    release(pml4,HIGH_REGION/4096);
release_args:
    release(address,LOW_RESERVATION/4096);
    return INVALID_KEY;
}

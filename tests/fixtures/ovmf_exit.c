// VM fixture. Shares the production exit, paging and descriptor-table code.
#include "../../efi/types.h"
#include "../../efi/owned.h"
#include "../../efi/entry_state.h"
#include "../../efi/acpi.h"
#include "../../efi/acpi_snapshot.h"
#include "../../entry/early_gates.h"
#include "../../entry/identity.h"
#include "../../entry/usb_handoff.h"
#include <pexpert/i386/boot.h>
#include "../../entry/boot_exit.h"

extern void blade_transition(D args,D entry,U stack);
extern void legacy_checkpoint(void);
_Static_assert(sizeof(boot_args)==4096,"fixture boot arguments size");
_Static_assert(__builtin_offsetof(boot_args,MemoryMap)==1032,"fixture map address");
_Static_assert(__builtin_offsetof(boot_args,MemoryMapSize)==1036,"fixture map size");
_Static_assert(__builtin_offsetof(boot_args,MemoryMapDescriptorSize)==1040,"fixture map stride");
_Static_assert(__builtin_offsetof(boot_args,MemoryMapDescriptorVersion)==1044,"fixture map version");
_Static_assert(__builtin_offsetof(boot_args,efiSystemTable)==1104,"fixture EFI table");
_Static_assert(__builtin_offsetof(System,runtime)==88,"fixture runtime table offset");
_Static_assert(__builtin_offsetof(System,count)==104,"fixture EFI configuration count");
_Static_assert(kBootArgsVersion==2,"fixture boot arguments version");

static Services *firmware;
static U extra_page;
static unsigned exits;

static int under_tcg(void){
    D a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
    if(!(c&(1U<<31)))return 0;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x40000000),"c"(0));
    return b==0x54474354 && c==0x43544743 && d==0x47435447; // TCGTCGTCGTCG
}

static void trace(const char *message){
    for(;*message;message++)__asm__ volatile("outb %0,$0xe9"::"a"((B)*message));
}

static U record_exit(void *image,U key){
    U (*finish)(void*,U)=firmware->slot[26];
    if(++exits==1){
        // Invalidate the first real map key through a firmware allocation.
        U (*claim)(D,D,U,U*)=firmware->slot[2];
        if(claim(0,2,1,&extra_page)){
            trace("FAIL changing the map key\n");
            return 0x8000000000000007ULL;
        }
    }
    U result=finish(image,key);
    if(exits==1 && result==INVALID_KEY)trace("OVMF rejected the stale map key\n");
    if(exits==2 && !result)trace("OVMF accepted the refreshed map key\n");
    return result;
}

static int prepare_acpi(System *st,boot_args *args){
    if(!system_crc(st)||!st->config||st->count>4096)return 0;
    const Guid acpi={0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0,0x80,0xc7,0x3c,0x88,0x81}};
    U rsdp=0;
    for(U i=0;i<st->count;i++){
        const Config *cfg=&st->config[i];
        if(cfg->id.a==acpi.a && cfg->id.b==acpi.b && cfg->id.c==acpi.c &&
           acpi_le(cfg->id.d,8)==acpi_le(acpi.d,8)){
            if(rsdp)return 0;
            rsdp=(U)cfg->table;
        }
    }
    U n=BLADE_MAP_CAPACITY,key=0,stride=0;
    D version=0;
    B *buffer=(B*)args+8192;
    U (*get_map)(U*,B*,U*,U*,D*)=st->boot->slot[4];
    if(get_map(&n,buffer,&key,&stride,&version) || version!=1 || n>BLADE_MAP_CAPACITY)return 0;
    AcpiMap map={buffer,n,stride};
    U physical=(U)args+4096+ACPI_SNAPSHOT_OFFSET;
    if(!make_acpi_snapshot((AcpiSnapshot*)physical,physical,&map,rsdp))return 0;
    args->efiSystemTable=physical;
    trace("ACPI-only EFI table prepared before exit\n");
    return 1;
}

U efi_main(void *image,System *st){
    if(!under_tcg())return INVALID_KEY;
    trace("OVMF rehearsal started\n");
    if(survey_cpu()!=compatible){
        trace("FAIL initial CPU state\n");
        return INVALID_KEY;
    }
    firmware=st->boot;
    U (*claim)(D,D,U,U*)=firmware->slot[2];
    const U bytes=12288+sizeof(boot_args)+BLADE_MAP_CAPACITY;
    U first=0xffffffffULL;
    if(claim(1,2,bytes/4096,&first)){
        trace("FAIL below-4-GiB allocation\n");
        return INVALID_KEY;
    }
    for(U i=0;i<bytes;i++)((volatile B*)first)[i]=0;
    W cs;
    __asm__ volatile("mov %%cs,%0":"=r"(cs));
    U code=(U)blade_transition;
    if(code>0x100000000ULL-BLADE_STUB_BYTES || (U)legacy_checkpoint>0xffffffffULL ||
       !early_gates((B*)first,(D)first,(D)code+BLADE_STOP_OFFSET,cs)){
        trace("FAIL transition placement or initial selector\n");
        return INVALID_KEY;
    }
    U stack=first+8192;
    boot_args *args=(boot_args*)stack;
    args->Revision=kBootArgsRevision1;
    args->Version=kBootArgsVersion;
    args->efiMode=kBootArgsEfiMode64;
    if(!prepare_acpi(st,args)){
        trace("FAIL ACPI-only EFI table preparation\n");
        return INVALID_KEY;
    }
    BootUsb boot;
    if(!boot_usb_find(firmware,image,0x000d1b36,&boot)||boot.address!=0x10||
       boot_usb_stop(firmware,&boot)!=USB_IDLE){
        trace("FAIL boot USB controller shutdown\n");
        boot_usb_resume(firmware,&boot);
        return INVALID_KEY;
    }
    trace("Boot xHCI detached before firmware exit\n");
    static Services wrapped;
    wrapped.slot[4]=firmware->slot[4];
    wrapped.slot[26]=record_exit;
    enum Result result=leave_firmware(&wrapped,image,args,first,first+bytes,code,stack,1);
    if(result==EXITED && exits==2)blade_transition((D)stack,(D)(U)legacy_checkpoint,stack);
    if(result==CANCEL || result==BAD_MAPPING)boot_usb_resume(firmware,&boot);
    trace(result==BAD_MAPPING?"FAIL firmware translation checks\n":
          result==CANCEL?"FAIL firmware map ownership\n":"FAIL firmware exit path\n");
    for(;;)__asm__ volatile("cli; hlt");
}

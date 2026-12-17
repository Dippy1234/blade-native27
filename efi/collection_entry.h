// Explicitly selected, private entry probe. The fallback remains a returning EFI.
#if !defined(BLADE_ACPI_SNAPSHOT) || !defined(BLADE_SYSTEM)
#error The entry probe needs a verified APFS identity and ACPI handoff
#endif
#include "../entry/early_gates.h"
#include "../entry/identity.h"
#include "../entry/usb_handoff.h"
#include "../entry/isolate.h"
#include "../entry/confirm.h"
#include "../entry/boot_exit.h"

extern void blade_transition(D args,D entry,U stack);
_Static_assert(BLADE_ENTRY>=0x100000 && BLADE_ENTRY<0x200000,"Intel pstart");
_Static_assert(BLADE_MAP_CAP==BLADE_MAP_CAPACITY,"collection memory map size");

static void discard_pending(Services *s){
    if(!collection_pending)return;
    B *tree=collection_pending+BLADE_SIZE+12288;
    for(D i=0;i<4096;i++)((volatile B*)tree)[i]=0;
    U (*release)(U,U)=s->slot[3];
    if(release((U)collection_pending,(BLADE_SURVEY_END-0x100000)/4096))
        puts16(L"\r\nCollection allocation release failed");
    collection_pending=0;
}

static void start_collection(System *st,void *image){
    if(!collection_pending)return;
    Services *s=st->boot;
    U code=(U)blade_transition;
    static IsoInventory inventory;
    static IsoState iso;
    BootUsb boot={0};
    iso=(IsoState){0};
    if((U)collection_pending!=0x100000 || code>0x100000000ULL-BLADE_STUB_BYTES ||
       survey_cpu()!=compatible){
        puts16(L"\r\nCollection entry CPU or memory prerequisites rejected");
        goto cancel;
    }
    // Nothing is changed until the owner confirms. Unknown bus masters or an
    // uncovered storage controller stop the entry here.
    iso_inventory(s,&inventory);
    if(!iso_preflight_ok(&inventory,0x68)||
       !boot_usb_find(s,image,0x9a178086,&boot)||boot.address!=0x68){
        puts16(L"\r\nCollection entry blocked by an unknown bus master, storage or boot USB");
        goto cancel;
    }
    puts16(L"\r\nRead-only APFS mount probe. The Arch NVMe will be detached first.");
    puts16(L"\r\nBoot may require a manual restart.\r\n");
    if(!confirm(st))goto cancel;
    // The active controller inventory may have changed during confirmation.
    iso_inventory(s,&inventory);
    if(!iso_preflight_ok(&inventory,boot.address)){
        puts16(L"\r\nCollection entry cancelled after PCI recheck");
        goto cancel;
    }
    W cs;
    __asm__ volatile("mov %%cs,%0":"=r"(cs));
    B *scratch=collection_pending+BLADE_SIZE;
    U stack=(U)scratch+8192;
    for(D i=0;i<8192;i++)scratch[i]=0;
    if(!early_gates(scratch,(D)(U)scratch,(D)code+BLADE_STOP_OFFSET,cs)){
        puts16(L"\r\nUnsupported code segment");
        goto cancel;
    }
    // Same order as the Blade rehearsal that passed on 17 December.
    D failed=iso_apply(s,&iso);
    if(failed<ISO_TARGETS){
        puts16(L"\r\nCollection entry cancelled: isolation refused by ");
        puts16(iso_targets[failed].name);
        goto cancel;
    }
    if(boot_usb_stop(s,&boot)!=USB_IDLE){
        puts16(L"\r\nCollection entry cancelled by boot USB shutdown");
        goto cancel;
    }
    iso_inventory(s,&inventory);
    if(!iso_handoff_ready(&inventory,boot.address)){
        puts16(L"\r\nCollection entry cancelled: a bus master outside the allowlist remains");
        goto cancel;
    }
    enum Result result=leave_firmware(s,image,(boot_args*)stack,0x100000,
        BLADE_SURVEY_END,code,stack,1);
    if(result==EXITED)blade_transition((D)stack,BLADE_ENTRY,stack);
    if(result==STOP || result==EXITED){
        // Firmware may have partially shut down. Its APIs are unavailable here.
        for(;;)__asm__ volatile("cli; hlt");
    }
    puts16(L"\r\nCollection entry cancelled by final memory map or translation check");
cancel:
    if(!boot_usb_resume(s,&boot))
        puts16(L"\r\nFirmware could not restore the boot USB controller");
    if(iso_restore(s,&iso))
        puts16(L"\r\nSome devices were not restored. Power off fully before starting Arch");
    discard_pending(s);
}

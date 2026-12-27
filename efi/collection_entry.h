// Explicitly selected, private entry probe. The fallback remains a returning EFI.
#if !defined(BLADE_ACPI_SNAPSHOT) || !defined(BLADE_SYSTEM)
#error The entry probe needs a verified APFS identity and ACPI handoff
#endif
#include "../entry/early_gates.h"
#include "../entry/identity.h"
#include "../entry/usb_handoff.h"
#include "../entry/isolate.h"
#include "../entry/confirm.h"
#include "../entry/countdown.h"
#include "../entry/boot_exit.h"

// The Thunderbolt xHCI at 0:d.0 that the USB drive is on: Tiger Lake H on the Blade, UP3 on the Surface.
#ifdef BLADE_SURFACE
#define BLADE_BOOT_USB 0x9a138086U
#else
#define BLADE_BOOT_USB 0x9a178086U
#endif
extern void blade_transition(D args,D entry,U stack);
_Static_assert(BLADE_ENTRY>=0x100000 && BLADE_ENTRY<0x200000,"Intel pstart");
_Static_assert(BLADE_MAP_CAP==BLADE_MAP_CAPACITY,"collection memory map size");

// The owner's account (tools/set_account.py) goes to the last pages of the memory map's buffer, which a map never fills.
// The kernel finds them there and checks them (rootprobe/blade_account.h); no file, no account.
#include "../rootprobe/blade_account.h"
#ifdef BLADE_WRITABLE_ROOT
static void clear_account(void){
    B *at=collection_pending+BLADE_SIZE+16384+BLADE_MAP_CAP-BLADE_ACCOUNT_BYTES;
    for(D i=0;i<BLADE_ACCOUNT_BYTES;i++)((volatile B*)at)[i]=0;
}
static void read_account(File *root){
    if(!collection_pending)return;
    clear_account();
    File *file=0;
    if(root->open(root,&file,L"\\BLADE-ACCOUNT.BIN",1,0)||!file)return;
    U n=0;
    if(file->seek(file,~(U)0)||file->getpos(file,&n)||n!=BLADE_ACCOUNT_BYTES||
       !read_at(file,0,collection_pending+BLADE_SIZE+16384+BLADE_MAP_CAP-BLADE_ACCOUNT_BYTES,n))clear_account();
    file->close(file);
}
#endif

static void discard_pending(Services *s){
    if(!collection_pending)return;
#ifdef BLADE_WRITABLE_ROOT
    clear_account();
#endif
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
    // Nothing is changed until the countdown ends. Unknown bus masters or an
    // uncovered storage controller stop the entry here.
    iso_inventory(s,&inventory);
#ifdef BLADE_SURFACE
    // Whichever of the two USB controllers the drive is on is stopped as the boot controller; the other is detached.
    int usb=boot_usb_find(s,image,BLADE_BOOT_USB,&boot)&&boot.address==0x68;
    if(!usb)usb=boot_usb_find(s,image,0xa0ed8086U,&boot)&&boot.address==0xa0;
    if(usb)iso_skip=boot.address;
#ifdef BLADE_INTERNAL_ROOT
    // Started from the Surface's own drive (EFI/BLADE27/MAC.EFI there, 2026-12-21): no boot USB; both USB controllers
    // and the NVMe are isolated like every other target.
    if(!usb){boot=(BootUsb){0};boot.address=ISO_NO_BOOT_USB;usb=1;}
#endif
    if(!usb||!iso_preflight_ok(&inventory,boot.address)){
#else
    if(!iso_preflight_ok(&inventory,0x68)||
       !boot_usb_find(s,image,BLADE_BOOT_USB,&boot)||boot.address!=0x68){
#endif
        puts16(L"\r\nCollection entry blocked by an unknown bus master, storage or boot USB");
#ifdef BLADE_SURFACE
        iso_name(&inventory,0);
#endif
        goto cancel;
    }
#if defined(BLADE_RECOVERY)
    puts16(L"\r\nApple Recovery on the Surface, started by Blade Native 27. Its internal drive is switched off first.");
#elif defined(BLADE_INTERNAL_ROOT)
    puts16(L"\r\nmacOS 27 from the Surface's internal drive, started by Blade Native 27.");
#elif defined(BLADE_SURFACE)
    puts16(L"\r\nmacOS 27 on the Surface. Its internal drive is switched off first. macOS writes to the USB drive.");
#elif defined(BLADE_WRITABLE_ROOT)
    puts16(L"\r\nmacOS 27 desktop test. The Arch NVMe will be detached first. macOS writes to the Micron.");
#else
    puts16(L"\r\nRead-only APFS mount probe. The Arch NVMe will be detached first.");
#endif
    puts16(L"\r\nBoot may require a manual restart.\r\n");
#ifdef BLADE_QUIET
    (void)countdown;                    // chosen in the start-up menu, or by not opening it
#else
    if(!countdown(st))goto cancel;
#endif
    // The active controller inventory may have changed during confirmation.
    iso_inventory(s,&inventory);
    if(!iso_preflight_ok(&inventory,boot.address)){
        puts16(L"\r\nCollection entry cancelled after PCI recheck");
#ifdef BLADE_SURFACE
        iso_name(&inventory,0);
#endif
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
#ifdef BLADE_VISIBLE
    puts16(L"\r\nPreparing hardware and XNU handoff.\r\n");
#endif
    // Same order as the Blade rehearsal that passed on 17 December.
    D failed=iso_apply(s,&iso);
    if(failed<ISO_TARGETS){
        puts16(L"\r\nCollection entry cancelled: isolation refused by ");
        puts16(iso_targets[failed].name);
        goto cancel;
    }
#ifdef BLADE_SURFACE
    if(!iso_nvidia_off(s)){
        puts16(L"\r\nCollection entry cancelled: the NVIDIA chip does not let go of memory");
        goto cancel;
    }
    if(iso_nv.count)puts16(L"  NVIDIA chip: quiet\r\n");
    puts16(L"  boot USB controller\r\n");
#endif
    if(boot.address!=ISO_NO_BOOT_USB&&boot_usb_stop(s,&boot)!=USB_IDLE){
        puts16(L"\r\nCollection entry cancelled by boot USB shutdown");
        goto cancel;
    }
    iso_inventory(s,&inventory);
    if(!iso_handoff_ready(&inventory,boot.address)){
        puts16(L"\r\nCollection entry cancelled: a bus master outside the allowlist remains");
#ifdef BLADE_SURFACE
        iso_name(&inventory,1);
#endif
        goto cancel;
    }
#ifdef BLADE_SURFACE
    // Linear screen, for a mark once the firmware's own text output is gone.
    U fb=0,fb_stride=0;
    {
        Gop *g=0;
        U (*locate)(Guid*,void*,void**)=s->slot[37];
        Guid gop={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
        if(!locate(&gop,0,(void**)&g)&&g&&g->mode&&g->mode->info&&g->mode->info->format==1){
            fb=g->mode->base;fb_stride=g->mode->info->stride;
        }
    }
    puts16(L"  leaving firmware: a green bar across the top means the kernel is being started\r\n");
#endif
#ifdef BLADE_QUIET
    if(diagnose)with_checks(((boot_args*)stack)->CommandLine);
    if(!diagnose){                      // the kernel hides its lines too (GRAPHICS_MODE), and leaves the logo where it is
        boot_args *quiet=(boot_args*)stack;
        if(quiet->CommandLine[0]=='-'&&quiet->CommandLine[1]=='v')quiet->CommandLine[0]=quiet->CommandLine[1]=' ';
        quiet->Video.v_display=GRAPHICS_MODE;
        quiet->flags|=kBootArgsFlagHiDPI|kBootArgsFlagBlackBg;  // Apple's loading bar: Retina size, for a black screen
        fb=0;                           // no green bar
    }
#endif
    enum Result result=leave_firmware(s,image,(boot_args*)stack,0x100000,
        BLADE_SURVEY_END,code,stack,1);
#ifdef BLADE_SURFACE
    if(result==EXITED&&fb)
        for(U y=0;y<24;y++)for(U x=0;x<fb_stride;x++)((volatile D*)fb)[y*fb_stride+x]=0x0000c040U;
#endif
    if(result==EXITED)blade_transition((D)stack,BLADE_ENTRY,stack);
    if(result==STOP || result==EXITED){
        // Firmware may have partially shut down. Its APIs are unavailable here.
        for(;;)__asm__ volatile("cli; hlt");
    }
    puts16(L"\r\nCollection entry cancelled by final memory map or translation check");
cancel:
#ifdef BLADE_SURFACE
    iso_nvidia_back();
#endif
    if(!boot_usb_resume(s,&boot))
        puts16(L"\r\nFirmware could not restore the boot USB controller");
    if(iso_restore(s,&iso))
        puts16(L"\r\nSome devices were not restored. Power off fully before starting Arch");
    discard_pending(s);
}

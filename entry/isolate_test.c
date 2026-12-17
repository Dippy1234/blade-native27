// Returning isolation rehearsal. Applies the pre-handoff device isolation,
// verifies it, restores every device and returns to firmware. No
// ExitBootServices, no kernel, no disk or variable writes.
#include "../efi/types.h"
#include "../efi/entry_state.h"
#include "isolate.h"
#include "usb_handoff.h"
#define BLADE_PREFLIGHT
#ifdef ISOLATE_QEMU
#define BOOT_USB_ID 0x000d1b36U
#define BOOT_USB_ADDRESS 0x10U
#else
#define BOOT_USB_ID 0x9a178086U
#define BOOT_USB_ADDRESS 0x68U
#endif

static Console *con;
static void puts16(const W *msg){con->print(con,msg);}
static void number(U x,D radix){
    W buf[22];
    D pos=21;
    buf[pos]=0;
    do {buf[--pos]=L"0123456789ABCDEF"[x%radix];x/=radix;} while(x);
    puts16(buf+pos);
}
#include "../efi/visible.h"

static IsoInventory before,after,restored;
static IsoState state;
static Guid nvme_passthru={0x52c78312,0x8edc,0x4233,{0x98,0xf2,0x1a,0x1a,0xa5,0xe3,0x88,0xa5}};

static void place(D a){number(a>>8,16);puts16(L":");number((a>>3)&31,16);puts16(L".");number(a&7,16);}

// Print bus-master functions, four per line. Return those outside the allowlist.
static D masters(const IsoInventory *r,const W *title,int mark){
    D shown=0,unexpected=0;
    puts16(title);
    for(D i=0;i<r->count;i++){
        if(!(r->command[i]&4))continue;
        int ok=iso_allowed(r->address[i],r->klass[i]);
        if(!ok)unexpected++;
        puts16(shown%4?L"  ":L"\r\n  ");
        place(r->address[i]);puts16(L"/");number(r->klass[i],16);
        if(mark&&!ok)puts16(L" !");
        shown++;
    }
    if(!shown)puts16(L" none");
    return unexpected;
}

static int nvme_driver(Services *s){
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    void *p=0;
    return state.handle[0]&&!handle(state.handle[0],&nvme_passthru,&p)&&p;
}

U efi_main(void *image,System *st){
    con=st->out;
    if(!con||!con->print||!st->boot)return 0x8000000000000002ULL;
    Services *s=st->boot;
    puts16(L"\r\nBLADE 27 | Isolation rehearsal | no kernel execution, devices restored");
    puts16(L"\r\nCPU: ");puts16(survey_cpu());
    iso_inventory(s,&before);
    puts16(L"\r\nPCI functions ");number(before.count,10);
    puts16(before.complete?L" complete":L" INCOMPLETE");
    masters(&before,L"\r\nBus masters before:",0);

    BootUsb boot;
    int usb_found=boot_usb_find(s,image,BOOT_USB_ID,&boot)&&boot.address==BOOT_USB_ADDRESS;
    int nvme_before=0;
    D failed=iso_apply(s,&state);
    if(state.handle[0])nvme_before=1;
    enum UsbHandoff usb=USB_REFUSED;
    if(failed==ISO_TARGETS&&usb_found)usb=boot_usb_stop(s,&boot);

    puts16(L"\r\nIsolate: ");
    if(failed<ISO_TARGETS){puts16(L"FAILED at ");puts16(iso_targets[failed].name);}
    else{
        for(D i=0;i<ISO_TARGETS;i++){
            if(i)puts16(L", ");
            puts16(iso_targets[i].name);
            if(state.by_config[i])puts16(L" (config write)");
        }
        puts16(L" off");
    }
    puts16(L"\r\nBoot xHCI 0:D.0: ");
    puts16(!usb_found?L"not identified":usb==USB_IDLE?L"detached, BM off":L"stop FAILED");
    int nvme_gone=nvme_before&&!nvme_driver(s);
    puts16(L" | NVMe firmware driver ");
    puts16(!state.had_driver[0]?L"was not started":nvme_gone?L"detached":L"STILL ATTACHED");

    iso_inventory(s,&after);
    D unexpected=masters(&after,L"\r\nBus masters isolated:",1);
    puts16(L"\r\nOutside allowlist: ");number(unexpected,10);

    // Restore everything, boot USB first so the drive returns before the NVMe.
    int usb_back=boot_usb_resume(s,&boot);
    D lost=iso_restore(s,&state);
    iso_inventory(s,&restored);
    D changed=0;
    if(restored.count!=before.count)changed++;
    for(D i=0;i<before.count;i++){
        int seen=0;
        for(D j=0;j<restored.count;j++)if(restored.address[j]==before.address[i]){
            seen=1;
            if((restored.command[j]&7)!=(before.command[i]&7)){
                changed++;
                puts16(L"\r\n  changed ");place(before.address[i]);
                puts16(L" command ");number(before.command[i]&7,16);
                puts16(L" -> ");number(restored.command[j]&7,16);
            }
        }
        if(!seen){changed++;puts16(L"\r\n  missing ");place(before.address[i]);}
    }
    int nvme_back=!state.had_driver[0]||nvme_driver(s);
    puts16(L"\r\nRestore: boot USB ");puts16(usb_back?L"back":L"FAILED");
    puts16(L" | NVMe driver ");puts16(!state.had_driver[0]?L"not needed":nvme_back?L"back":L"MISSING");
    puts16(L" | functions not restored ");number(lost,10);
    puts16(L" | command registers changed ");number(changed,10);

    int applied=before.complete&&failed==ISO_TARGETS&&usb==USB_IDLE&&nvme_gone&&after.complete;
    int back=usb_back&&nvme_back&&!lost&&!changed&&restored.complete;
    puts16(L"\r\n");
    if(applied&&back&&!unexpected)puts16(L"PASS - isolation applied, verified and fully restored");
    else if(applied&&back)puts16(L"REVIEW - isolation applied and restored; unlisted bus masters marked !");
    else if(back)puts16(L"FAIL - isolation incomplete; devices restored");
    else puts16(L"FAIL - restore incomplete: power off fully before booting Arch");

    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*locate)(Guid*,void*,void**)=s->slot[37];
    Guid gop={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
    Gop *g=0;
    if(st->outHandle && handle(st->outHandle,&gop,(void**)&g))g=0;
    if(!g&&locate(&gop,0,(void**)&g))g=0;
    visible_wait(st,g);
    return 0;
}

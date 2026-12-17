// No transition object or ExitBootServices call in this build.
#define BLADE_PREFLIGHT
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

static const W *check_ram(Services *s,Mode *mode){
    U (*claim)(D,D,U,U*)=s->slot[2];
    U (*release)(U,U)=s->slot[3];
    U address=START,count=(PAYLOAD_BYTES+EXTRA)/4096;
    static boot_args scratch;
    if(!video(mode,&scratch))return L"FAIL - unsupported framebuffer";
    if(claim(2,2,count,&address))return L"FAIL - contiguous RAM unavailable at 1 MiB";
    enum Result state=CANCEL;
    if(address==START)state=stage(s,0,mode,(B*)address,0);
    if(release(address,count))return L"FAIL - firmware page release";
    if(state==COPY_FAILED)return L"FAIL - XNU RAM readback";
#ifdef BLADE_MAPPING_TEST
    if(state==BAD_MAPPING)return L"FAIL - EFI code or stack mapping unverified";
    if(state==VERIFIED)return L"PASS - EFI code and stack identity mapped, XNU RAM verified";
#endif
    if(state!=VERIFIED)return L"FAIL - memory map or page ownership";
    return L"PASS - XNU staged, RAM verified and released";
}

U efi_main(void *image,System *st){
    (void)image;
    con=st->out;
    if(!con||!con->print)return INVALID_KEY;
    Services *s=st->boot;
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*locate)(Guid*,void*,void**)=s->slot[37];
    Guid id={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
    Gop *g=0;
#ifdef BLADE_MAPPING_TEST
    puts16(L"\r\nBLADE 27 | XNU mapping test | no kernel execution\r\nEFI code 0x");
    number((U)efi_main,16);
    puts16(L" stack top 0x");number(START+PAYLOAD_BYTES+8192,16);
    puts16(L"\r\n");
#else
    puts16(L"\r\nBLADE 27 | Intel XNU staging test | no kernel execution\r\n");
#endif
    if(st->outHandle && handle(st->outHandle,&id,(void**)&g))g=0;
    if(!g&&locate(&id,0,(void**)&g))g=0;
    Mode *mode=g?g->mode:0;
    if(mode&&mode->info){
        puts16(L"Framebuffer 0x");number(mode->base,16);
        puts16(L" stride ");number(mode->info->stride,10);
    }
    puts16(L"\r\nXNU bytes ");number(PAYLOAD_BYTES,10);
    puts16(L" entry 0x");number(PSTART,16);
    puts16(L"\r\nCPU: ");
    const W *cpu=survey_cpu();
    puts16(cpu);
    puts16(L"\r\n");
    puts16(cpu==compatible?check_ram(s,mode):L"FAIL - CPU state");
#ifdef BLADE_PCI_TEST
    PciReport inventory;
    int complete=inspect_pci(s,&inventory);
    puts16(L"\r\nPCI read-only | functions ");number(inventory.count,10);
    puts16(L" unreadable/duplicate ");number(inventory.unknown,10);
    puts16(L"\r\nMicron USB controller ");puts16(inventory.usb==1?L"seen":L"unconfirmed");
    puts16(L" | Arch NVMe ");puts16(inventory.nvme?L"seen":L"unconfirmed");
    puts16(L"\r\nStorage controllers ");number(inventory.storage,10);
    puts16(L" | bus mastering enabled ");number(inventory.masters,10);
    D shown=0;
    for(D k=0;k<inventory.count && shown<12;k++){
        if(!(inventory.command[k]&4) && (inventory.kind[k]>>16)!=1)continue;
        puts16(shown%3?L"  ":L"\r\n");
        D address=inventory.address[k];
        number(address>>8,16);puts16(L":");number((address>>3)&31,16);
        puts16(L".");number(address&7,16);puts16(L"/");number(inventory.kind[k],16);
        puts16(inventory.command[k]&4?L" BM":L" --");
        shown++;
    }
    puts16(L"\r\nPCI snapshot: ");
    puts16(!complete?L"INCOMPLETE":pci_blocked(&inventory)?L"BLOCKED":L"no blockers seen");
    puts16(L" | No handoff");
    g=0; // Keep all text visible on a short console.
#endif
    visible_wait(st,g);
    return 0;
}

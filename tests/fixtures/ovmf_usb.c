// Test-only application for the QEMU xHCI boot controller.
#include "../../efi/types.h"
#include "../../entry/usb_handoff.h"

#define QEMU_XHCI_ID 0x000d1b36U

typedef struct UsbBlock UsbBlock;
typedef struct {
    D id;
    B removable,present,logical,read_only,cache,pad[3];
    D block,alignment;
} UsbMedia;
struct UsbBlock {
    U revision;
    UsbMedia *media;
    void *reset;
    U (*read)(UsbBlock*,D,U,U,void*);
};
static _Alignas(4096) B sector[4096];
static B saved_path[2048];

static int under_tcg(void){
    D a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
    if(!(c&(1U<<31)))return 0;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x40000000),"c"(0));
    return b==0x54474354 && c==0x43544743 && d==0x47435447;
}
static void trace(const char *message){
    for(;*message;message++)__asm__ volatile("outb %0,$0xe9"::"a"((B)*message));
}

static int save_partition_path(Services *s,void *image){
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    UsbLoaded *loaded=0;
    B *path=0;
    if(handle(image,&usb_loaded_protocol,(void**)&loaded)||!loaded||!loaded->device||
       handle(loaded->device,&usb_path_protocol,(void**)&path)||!path)return 0;
    for(D pos=0;pos<=sizeof(saved_path)-4;){
        D length=path[pos+2]|path[pos+3]<<8;
        if(length<4||length>sizeof(saved_path)-pos)return 0;
        for(D i=0;i<length;i++)saved_path[pos+i]=path[pos+i];
        if(path[pos]==127)return path[pos+1]==255&&length==4;
        pos+=length;
    }
    return 0;
}
static int read_reconnected_partition(Services *s){
    Guid block={0x964e5b21,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*locate_path)(Guid*,B**,void**)=s->slot[20];
    B *remaining=saved_path;
    void *partition=0;
    UsbBlock *io=0;
    if(locate_path(&block,&remaining,&partition)||!partition||
       remaining[0]!=127||remaining[1]!=255||remaining[2]!=4||remaining[3]||
       handle(partition,&block,(void**)&io)||!io||!io->media||!io->media->present||
       !io->media->logical||!io->read||io->media->block!=512||
       io->read(io,io->media->id,0,512,sector))return 0;
    return sector[510]==0x55&&sector[511]==0xaa&&sector[82]=='F'&&sector[83]=='A';
}

U efi_main(void *image,System *st){
    if(!under_tcg())return EFI_PROTOCOL_MISSING;
    Services *s=st->boot;
    BootUsb boot;
    if(!boot_usb_find(s,image,QEMU_XHCI_ID,&boot)||!save_partition_path(s,image)){
        trace("FAIL could not identify the emulated USB boot controller\n");
        return EFI_PROTOCOL_MISSING;
    }
    trace("Verified QEMU xHCI from the loaded image device path\n");
    enum UsbHandoff stopped=boot_usb_stop(s,&boot);
    if(stopped!=USB_IDLE){
        trace("FAIL emulated xHCI stop or bus mastering readback\n");
        if(!boot_usb_resume(s,&boot))trace("FAIL USB restart\n");
        return EFI_PROTOCOL_MISSING;
    }
    trace("Firmware removed the xHCI driver and bus mastering is clear\n");
    if(!boot_usb_resume(s,&boot)||!read_reconnected_partition(s)){
        trace("FAIL USB restart or FAT readback\n");
        return EFI_PROTOCOL_MISSING;
    }
    trace("Firmware reconnected xHCI and read the original FAT partition\n");
    return 0;
}

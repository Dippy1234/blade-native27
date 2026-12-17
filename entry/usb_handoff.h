#include "pci_io.h"
// Disconnect the boot xHCI through its firmware driver after all files close.
// Resolve via LoadedImage.DeviceHandle, never via PCI device class alone.
static Guid usb_pci_protocol={0x4cf5b200,0x68b8,0x4ca5,{0x9e,0xec,0xb2,0x3e,0x3f,0x50,2,0x9a}};
static Guid usb_hc_protocol={0x3e745226,0x9818,0x45b6,{0xa2,0xac,0xd7,0xcd,0xe,0x8b,0xa2,0xbc}};
static Guid usb_loaded_protocol={0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0,0xa0,0xc9,0x69,0x72,0x3b}};
static Guid usb_path_protocol={0x09576e91,0x6d3f,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
typedef struct {D revision;void *parent,*system,*device;} UsbLoaded;
_Static_assert(__builtin_offsetof(UsbLoaded,device)==24,"LoadedImage.DeviceHandle");
typedef struct UsbHc {
    void *capabilities,*reset;
    U (*get_state)(struct UsbHc*,D*);
} UsbHc;
typedef struct {
    void *controller;
    D id,address;
    int disconnected;
} BootUsb;

enum UsbHandoff { USB_IDLE, USB_REFUSED, USB_RESTORE_NEEDED };
#define EFI_PROTOCOL_MISSING 0x8000000000000003ULL
#define PCI_ATTR_BUS_MASTER 0x0400ULL
#define PCI_CMD_BUS_MASTER 4U
#define PCI_XHCI_CLASS 0x0c0330U
enum { PCI_ATTRIBUTE_DISABLE=3, USB_HC_OPERATIONAL=1 };

static int usb_identity(BladePci *pci,D *id,D *address,D *command){
    U segment=~0ULL,bus=~0ULL,device=~0ULL,function=~0ULL;
    D header[3]={0};
    if(!pci||!pci->read||!pci->location||
       pci->location(pci,&segment,&bus,&device,&function)||
       segment||bus>255||device>31||function>7||
       pci->read(pci,2,0,3,header)||(header[2]>>8)!=PCI_XHCI_CLASS||
       !(W)header[0]||(W)header[0]==0xffff||(W)header[1]==0xffff)return 0;
    *id=header[0];
    *address=(bus<<8)|(device<<3)|function;
    *command=(W)header[1];
    return 1;
}

static int boot_usb_find(Services *s,void *image,D expected_id,BootUsb *boot){
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    U (*locate_path)(Guid*,B**,void**)=s->slot[20];
    UsbLoaded *loaded=0;
    B *path=0;
    void *controller=0;
    *boot=(BootUsb){0};
    if(!handle||!locate_path||handle(image,&usb_loaded_protocol,(void**)&loaded)||
       !loaded||!loaded->device||handle(loaded->device,&usb_path_protocol,(void**)&path)||
       !path||locate_path(&usb_pci_protocol,&path,&controller)||!controller||!path||
       path[0]!=3||path[1]!=5||path[2]!=6||path[3]!=0)return 0;
    BladePci *pci=0;
    UsbHc *host=0;
    D id,address,command,state=0;
    if(handle(controller,&usb_pci_protocol,(void**)&pci)||
       !usb_identity(pci,&id,&address,&command)||id!=expected_id||!(command&PCI_CMD_BUS_MASTER)||
       handle(controller,&usb_hc_protocol,(void**)&host)||!host||!host->get_state||
       host->get_state(host,&state)||state!=USB_HC_OPERATIONAL)return 0;
    *boot=(BootUsb){controller,id,address,0};
    return 1;
}

static int saved_usb_pci(Services *s,const BootUsb *boot,BladePci **pci,D *command){
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    D id,address;
    *pci=0;
    return boot->controller&&handle&&
           !handle(boot->controller,&usb_pci_protocol,(void**)pci)&&
           usb_identity(*pci,&id,&address,command)&&id==boot->id&&address==boot->address;
}

static enum UsbHandoff boot_usb_stop(Services *s,BootUsb *boot){
    U (*disconnect)(void*,void*,void*)=s->slot[31];
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    BladePci *pci;
    D command;
    void *protocol=0;
    if(!disconnect||!saved_usb_pci(s,boot,&pci,&command))return USB_REFUSED;
    boot->disconnected=1; // A driver may have partially detached even on failure.
    if(disconnect(boot->controller,0,0)||
       handle(boot->controller,&usb_hc_protocol,&protocol)!=EFI_PROTOCOL_MISSING||
       !saved_usb_pci(s,boot,&pci,&command))return USB_RESTORE_NEEDED;
    if(command&PCI_CMD_BUS_MASTER){
        if(!pci->attributes||pci->attributes(pci,PCI_ATTRIBUTE_DISABLE,PCI_ATTR_BUS_MASTER,0)||
           !saved_usb_pci(s,boot,&pci,&command)||(command&PCI_CMD_BUS_MASTER))
            return USB_RESTORE_NEEDED;
    }
    return USB_IDLE;
}

static int boot_usb_resume(Services *s,BootUsb *boot){
    if(!boot->disconnected)return 1;
    U (*connect)(void*,void**,B*,B)=s->slot[30];
    U (*handle)(void*,Guid*,void**)=s->slot[16];
    UsbHc *host=0;
    BladePci *pci;
    D command,state=0;
    if(!connect||!handle)return 0;
    // A partly disconnected controller can already have a host driver.
    (void)connect(boot->controller,0,0,1);
    if(!saved_usb_pci(s,boot,&pci,&command)||!(command&PCI_CMD_BUS_MASTER)||
       handle(boot->controller,&usb_hc_protocol,(void**)&host)||!host||!host->get_state||
       host->get_state(host,&state)||state!=USB_HC_OPERATIONAL)return 0;
    boot->disconnected=0;
    return 1;
}

#include <assert.h>
#include "../efi/types.h"
#include "../entry/usb_handoff.h"

static const D known_id=0x9a178086;
static B usb_node[]={3,5,6,0,3,0,127,255,4,0};
static UsbLoaded loaded={.device=&usb_node};
static unsigned case_number,disconnects,connects,disables;
static int live=1,bus_master=1;
static BladePci controller;

static U state(UsbHc *self,D *value){
    assert(self);
    *value=USB_HC_OPERATIONAL;
    return 0;
}
static UsbHc host={.get_state=state};

static U protocol(void *handle,Guid *id,void **out){
    if(id==&usb_loaded_protocol){
        assert(handle==&loaded);
        *out=&loaded;
    }else if(id==&usb_path_protocol){
        assert(handle==&usb_node);
        *out=usb_node;
    }else if(id==&usb_pci_protocol){
        assert(handle==&controller);
        *out=&controller;
    }else{
        assert(handle==&controller&&id==&usb_hc_protocol);
        if(!live)return EFI_PROTOCOL_MISSING;
        *out=&host;
    }
    return 0;
}
static U locate(Guid *id,B **path,void **handle){
    assert(id==&usb_pci_protocol&&*path==usb_node);
    *handle=&controller;
    return 0;
}
static U pci_read(BladePci *pci,D width,D offset,U count,void *out){
    assert(pci==&controller&&width==2&&offset==0&&count==3);
    D *values=out;
    values[0]=case_number==4&&!live?1:known_id;
    values[1]=bus_master?PCI_CMD_BUS_MASTER:0;
    values[2]=PCI_XHCI_CLASS<<8;
    return 0;
}
static U bdf(BladePci *pci,U *seg,U *bus,U *device,U *function){
    assert(pci==&controller);
    *seg=*bus=*function=0;
    *device=13;
    return 0;
}
static U attributes(BladePci *pci,D op,U bits,U *unused){
    assert(pci==&controller&&op==PCI_ATTRIBUTE_DISABLE&&bits==PCI_ATTR_BUS_MASTER&&!unused);
    disables++;
    if(case_number==3)return 1;
    bus_master=0;
    return 0;
}
static U disconnect(void *handle,void *driver,void *child){
    assert(handle==&controller&&!driver&&!child);
    disconnects++;
    live=0;
    bus_master=case_number!=0;
    return case_number==2;
}
static U connect(void *handle,void **driver,B *path,B recursive){
    assert(handle==&controller&&!driver&&!path&&recursive);
    connects++;
    live=bus_master=1;
    return 0;
}
int main(void){
    controller.read=pci_read;
    controller.location=bdf;
    controller.attributes=attributes;
    Services services={.slot={[16]=protocol,[20]=locate,[30]=connect,[31]=disconnect}};
    for(case_number=0;case_number<5;case_number++){
        BootUsb boot;
        assert(!boot_usb_find(&services,&loaded,1,&boot));
        usb_node[1]=4;
        assert(!boot_usb_find(&services,&loaded,known_id,&boot));
        usb_node[1]=5;
        assert(boot_usb_find(&services,&loaded,known_id,&boot)&&boot.address==0x68);
        assert(!disconnects&&!connects&&!disables);
        assert(boot_usb_stop(&services,&boot)==(case_number<2?USB_IDLE:USB_RESTORE_NEEDED));
        assert(boot.disconnected&&disconnects==1&&disables==(case_number==1||case_number==3));
        assert(boot_usb_resume(&services,&boot));
        assert(!boot.disconnected&&live&&bus_master&&connects==1);
        disconnects=connects=disables=0;
    }
}

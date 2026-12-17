#include <assert.h>
#include <string.h>
#include "../efi/types.h"
#include "../entry/pci.h"
static int scenario,released;
static BladePci usb,storage;
static void *handles[]={&usb,&storage};
static U list(D type,Guid *id,void *unused,U *n,void ***items){
    assert(type==2&&id->a==0x4cf5b200&&!unused);
    *items=handles;
    *n=scenario==1||scenario==2?1:scenario==3?129:2;
    return scenario==4;
}
static U release(void *items){
    assert(items==handles);
    released++;
    return scenario==5;
}
static U handle(void *item,Guid *id,void **p){
    assert(id->b==0x68b8);
    *p=item;
    return scenario==6;
}
static U read_header(BladePci *p,D width,D offset,U count,void *buffer){
    assert(width==2&&!offset&&count==3);
    D *d=buffer;
    d[0]=p==&usb?0x9a178086:0x50121987;
    d[1]=scenario==2?4:0;
    d[2]=p==&usb?0x0c033000:0x01080200;
    if(scenario==7)d[0]=0xffffffff;
    return scenario==8;
}
static U location(BladePci *p,U *seg,U *bus,U *dev,U *fn){
    *seg=scenario==9;
    *bus=p==&usb||scenario==10?0:2;
    *dev=*bus?0:13;
    *fn=0;
    return scenario==11;
}
int main(void){
    Services s={0};
    PciReport report;
    assert(!inspect_pci(&s,&report));
    usb.read=read_header;usb.location=location;storage=usb;
    s.slot[36]=list;s.slot[16]=handle;s.slot[6]=release;
    for(scenario=0;scenario<=11;scenario++){
        released=0;
        memset(&report,0xcc,sizeof(report));
        int ok=inspect_pci(&s,&report);
        assert(ok==(scenario<3));
        assert(released==(scenario!=4));
        if(ok)assert(pci_blocked(&report)==(scenario!=1));
        if(!scenario)assert(report.storage==1&&report.nvme==1&&!report.masters);
        if(scenario==2)assert(report.masters==1&&!report.storage);
        assert(pci_only_boot_usb_master(&report,0x68)==(scenario==2));
        assert(!pci_only_boot_usb_master(&report,0x70));
    }
}

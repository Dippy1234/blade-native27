// Private QEMU-only boot of the full collection with the production boot data.
// QEMU preloads the payload at STAGE. OVMF keeps reserved pages inside the
// Blade's fixed range, so the copy to 1 MiB happens after ExitBootServices.
#include "range.h"
#include "binding.h"
#include "../../efi/types.h"
static void puts16(const W *s){(void)s;}
static void number(U x,D radix){(void)x;(void)radix;}
#include "../../efi/acpi.h"
#include "rehearsal_stage.h"
#include "../../entry/early_gates.h"
#include "../../entry/identity.h"
#include "../../entry/usb_handoff.h"
#include "../../entry/boot_exit.h"
extern void blade_transition(D args,D entry,U stack);
#define MOVE (STAGE-0x100000)

static void trace(const char *s){for(;*s;s++)__asm__ volatile("outb %0,$0xe9"::"a"((B)*s));}
static void trace_number(const char *label,U v){
    char hex[17]={0};
    for(int i=15;i>=0;i--,v>>=4)hex[i]="0123456789abcdef"[v&15];
    trace(label);trace(hex);trace("\n");
}
static __attribute__((noreturn)) void halt(void){for(;;)__asm__ volatile("cli; hlt");}
static D pci_read(D reg){
    D v;
    __asm__ volatile("outl %0,%w1"::"a"(0x80001800U|reg),"Nd"(0xcf8));
    __asm__ volatile("inl %w1,%0":"=a"(v):"Nd"(0xcfc));
    return v;
}
static U high_screen(void){
    if(pci_read(0)!=0x11101af4U)return 0;
    U bar=((U)pci_read(0x1c)<<32)|(pci_read(0x18)&~15U);
    D command=pci_read(4)|2;
    __asm__ volatile("outw %w0,%w1"::"a"(command),"Nd"(0xcfc));
    return bar>=(68ULL<<30)?bar:0;
}
// Same rows as OVMF's map, with the Blade range as one LoaderData row.
static U blade_map(B *map,U n,U stride,B *scratch){
    U used=0;
    int added=0;
    for(U p=0;p<n;p+=stride){
        const U *row=(const U*)(map+p);
        U a=row[1],b=a+row[3]*4096;
        for(int part=0;part<3;part++){
            U x=a,y=b,type=(D)row[0];
            if(part==0){if(y>0x100000)y=0x100000;}
            if(part==1){if(added||b<=0x100000)continue;added=1;x=0x100000;y=BLADE_SURVEY_END;type=2;}
            if(part==2){if(x<BLADE_SURVEY_END)x=BLADE_SURVEY_END;}
            if(x>=y)continue;
            U *out=(U*)(scratch+used);
            for(U j=0;j<stride/8;j++)out[j]=row[j];
            out[0]=type;out[1]=x;out[3]=(y-x)/4096;
            if(part==1)out[4]=15;
            used+=stride;
        }
    }
    for(U i=0;i<used;i++)map[i]=scratch[i];
    return used;
}
U efi_main(void *image,System *st){
    B port;
    __asm__ volatile("inb $0xe9,%0":"=a"(port));
    U screen=high_screen(),sp;
    __asm__ volatile("mov %%rsp,%0":"=r"(sp));
    if(port!=0xe9||!screen||sp<BLADE_SURVEY_END+65536||(U)efi_main<BLADE_SURVEY_END){trace("FAIL not the test VM\n");return 1;}
    Services *s=st->boot;
    U (*alloc)(D,D,U,U*)=s->slot[2];
    U base=STAGE,work=0x3fffffff;
    if(alloc(2,2,RANGE/4096,&base)||alloc(1,2,66,&work)||work<BLADE_SURVEY_END){trace("FAIL staging allocation\n");return 1;}
    U sum=0;
    for(U i=0;i<BLADE_SIZE;i+=8)sum=(sum<<1|sum>>63)^*(volatile U*)(base+i);
    if(sum!=PAYLOAD_SUM){trace("FAIL staged payload\n");return 1;}
    for(U i=BLADE_SIZE;i<RANGE;i++)((volatile B*)base)[i]=0;
    U rsdp=0;
    Guid acpi={0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0,0x80,0xc7,0x3c,0x88,0x81}};
    for(U i=0;i<st->count;i++){
        int same=1;
        for(int j=0;j<16;j++)if(((B*)&st->config[i].id)[j]!=((B*)&acpi)[j])same=0;
        if(same)rsdp=(U)st->config[i].table;
    }
    Info info={.version=0,.width=2560,.height=1440,.format=1,.stride=2560};
    Mode mode={.info=&info,.size=sizeof(info),.base=screen,.bytes=2560*1440*4};
    platform=(Platform){(U)st,&mode,1,0,0,0};
    platform_rsdp=rsdp;
    const W *status=rehearse(s,(B*)base);
    if(!collection_pending){
        trace("FAIL ");
        for(;*status;status++)__asm__ volatile("outb %0,$0xe9"::"a"((B)*status));
        trace("\n");
        return 1;
    }
    boot_args *args=(boot_args*)(base+BLADE_SIZE+8192);
    U stack=(U)args;
    W cs;
    __asm__ volatile("mov %%cs,%0":"=r"(cs));
    if(!early_gates((B*)(stack-8192),(D)(PAYLOAD_END),(D)(U)blade_transition+BLADE_STOP_OFFSET,cs)){trace("FAIL gates\n");return 1;}
    BootUsb boot={0};
    if(!boot_usb_find(s,image,0x000d1b36,&boot)||boot_usb_stop(s,&boot)!=USB_IDLE){trace("FAIL USB\n");return 1;}
    enum Result result=leave_firmware(s,image,args,base,base+RANGE,(U)blade_transition,stack,1);
    if(result!=EXITED){trace_number("FAIL firmware exit ",result);halt();}
    trace("Firmware exited\n");
    U *top=(U*)work;
    for(U i=0;i<512;i++){top[i]=0;top[512+i]=(i<<30)|0x83;}
    top[0]=(work+4096)|3;
    __asm__ volatile("cli; mov %0,%%cr3"::"r"(work):"memory");
    args->MemoryMapSize=blade_map((B*)(U)args->MemoryMap,args->MemoryMapSize,args->MemoryMapDescriptorSize,(B*)(work+8192));
    args->MemoryMap-=MOVE;
    for(U i=0;i<RANGE/8;i++)((volatile U*)0x100000)[i]=((volatile U*)base)[i];
    trace_number("Framebuffer: ",screen);
    trace("Entering XNU pstart\n");
    stack-=MOVE;
    blade_transition((D)stack,BLADE_ENTRY,stack);
    halt();
}

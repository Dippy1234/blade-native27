// The Surface with its NVIDIA chip switched on: a pretend firmware with the laptop's own devices. The chip may be a bus master before the start,
// is quiet after iso_nvidia_off(), comes back when the start is called off, and nothing else unknown is let through.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../efi/types.h"
static char said[4000];
static void puts16(const W *t){size_t n=strlen(said);while(*t&&n<sizeof(said)-1)said[n++]=(char)*t++;said[n]=0;}
#include "../entry/isolate.h"

typedef struct { BladePci io; D address,h[3]; int stubborn; } Dev;
static Dev dev[12];static D count;static void *handles[12];
static U rd(BladePci *p,D width,D at,U n,void *to){assert(width==2&&!at&&n==3);memcpy(to,((Dev*)p)->h,12);return 0;}
static U wr(BladePci *p,D width,D at,U n,void *v){assert(width==1&&at==4&&n==1);if(!((Dev*)p)->stubborn)((Dev*)p)->h[1]=(((Dev*)p)->h[1]&0xffff0000)|*(W*)v;return 0;}
static U loc(BladePci *p,U *s,U *b,U *d,U *f){D a=((Dev*)p)->address;*s=0;*b=a>>8;*d=a>>3&31;*f=a&7;return 0;}
static U attr(BladePci *p,D op,U bits,U *r){(void)p;(void)op;(void)bits;(void)r;return ISO_UNSUPPORTED;}
static U list(D a,Guid *g,void *k,U *n,void ***o){(void)a;(void)g;(void)k;*n=count;*o=handles;return 0;}
static U handle(void *h,Guid *g,void **o){(void)g;*o=h;return 0;}
static U release(void *p){(void)p;return 0;}
static void add(D address,D id,D klass,D command){Dev *d=&dev[count];memset(d,0,sizeof(*d));d->io.read=rd;d->io.write=(void*)wr;d->io.location=loc;d->io.attributes=attr;d->address=address;d->h[0]=id;d->h[1]=command;d->h[2]=klass<<8;handles[count++]=d;}
static void surface(D nvidia){
    count=0;
    add(0x000,0x9a148086,0x060000,6);add(0x010,0x9a498086,0x030000,7);add(0x030,0x9a098086,0x060400,7);add(0x100,0x501515b7,0x010802,6);
    add(0x068,0x9a138086,0x0c0330,6);add(0x0a0,0xa0ed8086,0x0c0330,6);add(0x086,0xa0d08086,0x090100,6);
    if(nvidia){add(0x0e8,0xa0b08086,0x060400,7);add(0x200,0x25a010de,0x030200,nvidia);add(0x201,0x229110de,0x040300,nvidia);}
}
int main(void){
    static U slots[64];Services *s=(Services*)(void*)slots;
    IsoInventory r;
    s->slot[36]=(void*)list;s->slot[16]=(void*)handle;s->slot[6]=(void*)release;
    for(int on=0;on<2;on++){
        D command=on?7:3;
        surface(command);iso_inventory(s,&r);assert(r.complete&&r.count==10);
        assert(iso_preflight_ok(&r,ISO_NO_BOOT_USB)&&iso_preflight_ok(&r,0x068));
        assert(iso_nvidia_off(s)&&iso_nv.count==(on?2:0));
        assert(!(dev[8].h[1]&4)&&!(dev[9].h[1]&4)&&(dev[7].h[1]&4)&&(dev[1].h[1]&4));   // its bridge and Intel's graphics are left alone
        iso_nvidia_back();assert((dev[8].h[1]&0xffff)==command&&!iso_nv.count);
    }
    surface(7);iso_inventory(s,&r);                                       // not quiet: no start
    for(D i=2;i<7;i++)r.command[i]&=~4U;
    assert(!iso_handoff_ready(&r,ISO_NO_BOOT_USB));
    (void)iso_nvidia_off(s);iso_inventory(s,&r);for(D i=2;i<7;i++)r.command[i]&=~4U;
    assert(iso_handoff_ready(&r,ISO_NO_BOOT_USB));
    surface(7);dev[8].stubborn=1;assert(!iso_nvidia_off(s));               // does not let go
    surface(0);iso_inventory(s,&r);assert(iso_preflight_ok(&r,ISO_NO_BOOT_USB)&&iso_nvidia_off(s)&&!iso_nv.count);   // switched off, as until now
    said[0]=0;iso_name(&r,0);assert(!said[0]);
    add(0x300,0x12345678,0x028000,6);iso_inventory(s,&r);assert(!iso_preflight_ok(&r,ISO_NO_BOOT_USB));
    iso_name(&r,0);assert(strstr(said,"00000300 12345678 00028000 00000006"));
    surface(7);add(0x300,0x000110de,0x010802,6);iso_inventory(s,&r);assert(!iso_preflight_ok(&r,ISO_NO_BOOT_USB));   // storage is never NVIDIA's graphics
    surface(7);dev[3].address=0x200;dev[8].address=0x100;dev[9].address=0x101;iso_inventory(s,&r);   // the drive has moved to another place
    assert(!iso_preflight_ok(&r,ISO_NO_BOOT_USB));said[0]=0;iso_name(&r,0);assert(strstr(said,"00000200 501515b7"));
    puts("right");return 0;
}

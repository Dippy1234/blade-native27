#include <cassert>
#include <cstring>
#include "../rootprobe/guard.h"
#include "../rootprobe/bsd_device.h"
static const char vol[]="12345678-1234-1234-abcd-1234567890ab";
static const char part[]="12345678-1234-1234-abcd-1234567890ac";
static BladeRoot fresh() {
    BladeRoot g;
    memcpy(g.volume,vol,37);
    memcpy(g.partition,part,37);
    return g;
}
static void partition(BladeRoot &g) {g.ancestor(part,36,false,0,0,false);}
static void nvme(BladeRoot &g) {g.ancestor(nullptr,0,false,0,0,true);}
static void usb(BladeRoot &g) {g.ancestor(nullptr,0,true,0x152d,0xf583,false);}
int main() {
    auto g=fresh();
    assert(!BladeRoot{}.ready());
    assert(g.ready() && !g.allowed());
    assert(g.matchesVolume("12345678-1234-1234-ABCD-1234567890AB",36));
    assert(!g.matchesVolume(nullptr,36) && !g.matchesVolume(part,36));
    assert(!blade_uuid("00000000-0000-0000-0000-000000000000",36));
    for(unsigned i=0;i<36;i++){
        assert(!blade_uuid(vol,i));
        auto bad=fresh(); bad.volume[i]='x';assert(!bad.ready());
    }
    memcpy(g.partition,vol,37); assert(!g.ready());
#ifdef BLADE_INTERNAL_ROOT
    // The Surface's internal drive: partition, then the NVMe controller, once; any USB on the way refuses.
    g=fresh();partition(g);assert(!g.allowed());nvme(g);assert(g.allowed());
    nvme(g);assert(!g.allowed());
    g=fresh();nvme(g);partition(g);assert(!g.allowed());
    g=fresh();partition(g);nvme(g);usb(g);assert(!g.allowed());
    g=fresh();partition(g);usb(g);assert(!g.allowed());
    g=fresh();partition(g);partition(g);nvme(g);assert(!g.allowed());
#else
    g=fresh();partition(g);nvme(g);assert(!g.allowed());   // an NVMe drive alone is not the USB drive
    g=fresh();partition(g);assert(!g.allowed());usb(g);assert(g.allowed());
    usb(g);assert(!g.allowed());
    g=fresh();usb(g);partition(g);assert(!g.allowed());
    g=fresh();partition(g);partition(g);usb(g);assert(!g.allowed());
    g=fresh();partition(g);g.ancestor(nullptr,0,true,0x152d,0x1234,false);assert(!g.allowed());
    g=fresh();g.ancestor(vol,36,false,0,0,false);usb(g);assert(!g.allowed());
#endif
    assert(blade_bsd_device("disk3s5",7,14,5));
    assert(blade_bsd_device("disk12s2s1",10,14,5));
    assert(!blade_bsd_device("disk333",7,14,5));
    assert(!blade_bsd_device("disk3s5x",8,14,5));
    assert(!blade_bsd_device("disk3s55",7,14,5));
    assert(!blade_bsd_device("disk3s5",7,0,5));
    assert(!blade_bsd_device("disk3s5",7,256,5));
    assert(!blade_bsd_device("disk3s5",7,14,0x1000000));
    assert(!blade_bsd_device("disk3s5",7,255,0xffffff));
}

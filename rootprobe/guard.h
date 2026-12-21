// Read-only enumeration probe. A future loader supplies distinct volume and
// backing partition UUIDs in /chosen. Never infer either from size or order.
#include "identity.h"
// The USB bridge the system disk must be behind: the Micron's JMicron, or the Samsung FIT stick on the Surface.
#ifdef BLADE_RECOVERY
#define BLADE_ROOT_USB_VENDOR 0x090cu
#define BLADE_ROOT_USB_PRODUCT 0x1000u
#else
#define BLADE_ROOT_USB_VENDOR 0x152du
#define BLADE_ROOT_USB_PRODUCT 0xf583u
#endif
struct BladeRoot : BladeIdentity {
    BladeRoot() : BladeIdentity{} {}
    bool seenPartition = false;
    bool seenUSB = false;
    bool denied = false;
    bool ready() const {
        return blade_identity_valid(this);
    }
    bool matchesVolume(const char *id, unsigned len) const {
        return ready() && blade_uuid(id,len) && blade_equal(id,volume);
    }
    void ancestor(const char *id, unsigned len, bool usb, unsigned vendor, unsigned product, bool nvme) {
        if (blade_uuid(id,len) && blade_equal(id,partition)) {
            if (seenPartition || seenUSB) denied = true;
            seenPartition = true;
        }
#ifdef BLADE_INTERNAL_ROOT
        // macOS 27 on the Surface's internal drive: the partition must be behind Apple's NVMe controller, once, and nothing
        // on the way may be USB. (seenUSB stands for "the expected bus was seen".)
        (void)vendor; (void)product;
        if (usb) denied = true;
        if (nvme) {
            if (!seenPartition || seenUSB) denied = true;
            seenUSB = true;
        }
#else
        (void)nvme;
        if (usb) {
            if (!seenPartition || seenUSB || vendor!=BLADE_ROOT_USB_VENDOR || product!=BLADE_ROOT_USB_PRODUCT) denied=true;
            seenUSB=true;
        }
#endif
    }
    // Apple's Recovery is HFS+: no container, the partition is the root media. It counts as the partition once.
    void rootIsPartition() { if (seenPartition || seenUSB) denied = true; seenPartition = true; }
    bool allowed() const { return ready() && !denied && seenUSB && seenPartition; }
};

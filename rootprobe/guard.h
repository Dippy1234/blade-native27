// Read-only enumeration probe. A future loader supplies distinct volume and
// backing partition UUIDs in /chosen. Never infer either from size or order.
#include "identity.h"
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
    void ancestor(const char *id, unsigned len, bool usb, unsigned vendor, unsigned product) {
        if (blade_uuid(id,len) && blade_equal(id,partition)) {
            if (seenPartition || seenUSB) denied = true;
            seenPartition = true;
        }
        if (usb) {
            if (!seenPartition || seenUSB || vendor!=0x152d || product!=0xf583) denied=true;
            seenUSB=true;
        }
    }
    bool allowed() const { return ready() && !denied && seenUSB && seenPartition; }
};

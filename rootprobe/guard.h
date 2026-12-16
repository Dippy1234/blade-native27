// Read-only enumeration probe. A future loader supplies distinct volume and
// backing partition UUIDs in /chosen. Never infer either from size or order.
static bool blade_uuid(const char *s, unsigned n)
{
    if (!s || n != 36) return false;
    bool nonzero = false;
    for (unsigned i = 0; i < n; ++i) {
        char c = s[i];
        if (i==8 || i==13 || i==18 || i==23) {
            if (c!='-') return false;
        } else {
            if (!((c>='0' && c<='9') || (c>='A' && c<='F') || (c>='a' && c<='f'))) return false;
            if (c!='0') nonzero = true;
        }
    }
    return nonzero;
}
static bool blade_equal(const char *a, const char *b)
{
    for (unsigned i=0; i<36; ++i) {
        if ((a[i] | 32) != (b[i] | 32)) return false;
    }
    return true;
}
struct BladeRoot {
    char volume[37] = {};
    char partition[37] = {};
    bool seenPartition = false;
    bool seenUSB = false;
    bool denied = false;
    bool ready() const {
        return blade_uuid(volume,36) && blade_uuid(partition,36) && !blade_equal(volume,partition);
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

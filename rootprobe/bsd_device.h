// BSD names reported by IOMedia for APFS volumes, such as disk3s5.
static inline bool blade_bsd_device(const char *name,unsigned length,
                                   unsigned long long major_number,unsigned long long minor_number)
{
    if (!name || length < 7 || length > 31 || !major_number ||
        major_number > 255 || minor_number > 0xffffff ||
        (major_number == 255 && minor_number == 0xffffff)) {
        return false;
    }
    if (name[0] != 'd' || name[1] != 'i' || name[2] != 's' || name[3] != 'k') {
        return false;
    }
    unsigned i=4;
    unsigned slices=0;
    for (;;) {
        unsigned start=i;
        while (i < length && name[i] >= '0' && name[i] <= '9') {
            ++i;
        }
        if (i == start) {
            return false;
        }
        if (i == length) {
            return slices != 0 && name[i] == '\0';
        }
        if (name[i++] != 's') {
            return false;
        }
        ++slices;
    }
}

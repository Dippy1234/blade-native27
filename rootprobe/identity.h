#pragma once
#include <stdbool.h>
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
typedef struct {char volume[37],partition[37];} BladeIdentity;
static inline bool blade_identity_valid(const BladeIdentity *id)
{
    return id && !id->volume[36] && !id->partition[36] &&
           blade_uuid(id->volume,36) && blade_uuid(id->partition,36) &&
           !blade_equal(id->volume,id->partition);
}

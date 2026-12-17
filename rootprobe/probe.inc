#include "guard.h"
#ifdef BLADE_ROOT_MOUNT
#include "bsd_device.h"
#endif
static bool blade_read_id(IORegistryEntry *chosen, const char *key, char *out)
{
    OSObject *obj = chosen->copyProperty(key);
    OSData *data = OSDynamicCast(OSData, obj);
    bool ok = data && data->getLength()==37;
    if (ok) {
        memcpy(out, data->getBytesNoCopy(), 37);
        ok = !out[36] && blade_uuid(out,36);
    }
    OSSafeReleaseNULL(obj);
    return ok;
}
static unsigned blade_usb_id(IORegistryEntry *entry, const char *key)
{
    OSObject *obj = entry->copyProperty(key);
    OSNumber *num = OSDynamicCast(OSNumber, obj);
    unsigned val = num && num->unsigned64BitValue() <= 65535 ? num->unsigned32BitValue() : 0;
    OSSafeReleaseNULL(obj);
    return val;
}
kern_return_t
#ifdef BLADE_ROOT_MOUNT
IOFindBSDRoot(char *name, unsigned int capacity, dev_t *device, u_int32_t *flags)
#else
IOFindBSDRoot(char *, unsigned int, dev_t *, u_int32_t *)
#endif
{
    BladeRoot guard;
    IORegistryEntry *chosen = IORegistryEntry::fromPath("/chosen", gIODTPlane);
    if (!chosen || !blade_read_id(chosen,"blade-volume-uuid",guard.volume)
        || !blade_read_id(chosen,"blade-partition-uuid",guard.partition) || !guard.ready())
        panic("Blade Native 27: missing external root identity");
    chosen->release();
#ifdef BLADE_ROOT_MOUNT
    if (!blade_equal(guard.volume, BLADE_EXPECTED_VOLUME) ||
        !blade_equal(guard.partition, BLADE_EXPECTED_PARTITION))
        panic("Blade Native 27: external root identity differs from the bound image");
#endif
    OSString *uuid = OSString::withCString(guard.volume);
    OSDictionary *match = IOUUIDMatching();
    if (!match || !uuid) panic("Blade Native 27: no UUID matcher");
    IOService::publishResource("boot-uuid",uuid);
    uuid->release();
    IOService *resource = IOService::waitForMatchingService(match,60ULL*kSecondScale);
    match->release();
    if (!resource) panic("Blade Native 27: external volume timeout");
    OSObject *obj = resource->copyProperty("boot-uuid-media");
    resource->release();
    IOService *media = OSDynamicCast(IOService,obj);
    if (!media || !media->metaCast("IOMedia")) panic("Blade Native 27: no media");
#ifdef BLADE_ROOT_MOUNT
    media->retain();
#endif
    IORegistryEntry *node = media;
    for (unsigned depth=0; depth<64; ++depth) {
        OSObject *prop = node->copyProperty("UUID");
        OSString *s = OSDynamicCast(OSString,prop);
        const char *id = s ? s->getCStringNoCopy() : nullptr;
        unsigned len = s ? s->getLength() : 0;
        if (!depth) {
            if (!guard.matchesVolume(id,len)) panic("Blade Native 27: wrong volume");
        } else {
            bool usb = node->metaCast("IOUSBHostDevice") != nullptr;
            guard.ancestor(node->metaCast("IOMedia") ? id : nullptr,len,usb,
                usb ? blade_usb_id(node,"idVendor") : 0,usb ? blade_usb_id(node,"idProduct") : 0);
        }
        OSSafeReleaseNULL(prop);
        IORegistryEntry *next = node->copyParentEntry(gIOServicePlane);
        node->release();
        node = next;
        if (!node) break;
    }
    if (node || !guard.allowed()) panic("Blade Native 27: unverified external ancestry");
#ifdef BLADE_ROOT_MOUNT
    OSObject *name_property = media->copyProperty(kIOBSDNameKey);
    OSObject *major_property = media->copyProperty(kIOBSDMajorKey);
    OSObject *minor_property = media->copyProperty(kIOBSDMinorKey);
    OSString *bsd_name = OSDynamicCast(OSString, name_property);
    OSNumber *major_number = OSDynamicCast(OSNumber, major_property);
    OSNumber *minor_number = OSDynamicCast(OSNumber, minor_property);
    if (!name || !device || !flags || !bsd_name || !major_number || !minor_number ||
        bsd_name->getLength() >= capacity ||
        !blade_bsd_device(bsd_name->getCStringNoCopy(), bsd_name->getLength(),
            major_number->unsigned64BitValue(), minor_number->unsigned64BitValue()))
        panic("Blade Native 27: external APFS volume has no valid BSD device");
    memcpy(name, bsd_name->getCStringNoCopy(), bsd_name->getLength() + 1);
    *device = makedev(major_number->unsigned32BitValue(), minor_number->unsigned32BitValue());
    *flags = 0;
    name_property->release();
    major_property->release();
    minor_property->release();
    media->release();
    return KERN_SUCCESS;
#else
    panic("Blade Native 27: USB ancestry matched, stopped before mount");
#endif
}

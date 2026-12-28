#include <i386/cpuid.h>
#include "guard.h"
#if defined(BLADE_SURFACE) && defined(BLADE_LAUNCHD) && !defined(BLADE_RECOVERY)
#include <libkern/c++/OSKext.h>
#endif
#ifdef BLADE_LAUNCHD
extern "C" unsigned blade_stuck_drivers(boolean_t print);
#endif
#include "usb_report.inc"
#ifdef BLADE_DESKTOP
#include "trackpad_report.inc"
#include "wireless_report.inc"
#include "gpu_test.inc"
#include "blade_gpu.inc"
#include "gpu_wait.inc"
#include "pointer.inc"
#include "backlight.inc"
#include "panel.inc"
#include "supply.inc"
#include "flip.inc"
#include "screen_rest.inc"
#include "screen_deep.inc"
#include "screen_dark.inc"
#include "power_port.inc"
#endif
#ifdef BLADE_ROOT_MOUNT
#include "bsd_device.h"
#endif
#ifdef BLADE_DESKTOP
#include "display.inc"
#endif
extern "C" { UInt32 blade_tree_free; }     // 1: the hold on the device tree is gone
// Is the charger in? For darwin27/speed_auto.h, from one thread only. Not known: no. The battery driver stays for ever once it is there.
extern "C" bool blade_charger_in(void);
extern "C" bool
blade_charger_in(void)
{
    static IOService *battery;
    if (!battery) {
        OSDictionary *match = IOService::serviceMatching("BladeBattery");
        battery = match ? IOService::copyMatchingService(match) : nullptr;
        OSSafeReleaseNULL(match);
    }
    OSObject *said = battery ? battery->copyProperty("ExternalConnected") : nullptr;
    const bool in = said == kOSBooleanTrue;
    OSSafeReleaseNULL(said);
    return in;
}
// Every driver that is busy, for darwin27/watch.inc.
extern "C" void blade_tree_say(void);
extern "C" void
blade_tree_say(void)
{
    IOService *root = IOService::getServiceRoot();
    IORegistryIterator *walk = IORegistryIterator::iterateOver(root, gIOServicePlane, kIORegistryIterateRecursively);
    unsigned said = 0;
    blade_say("blade-stuck tree: busy %u, let go %u\n", root ? root->getBusyState() : 0, blade_tree_free);
    for (IORegistryEntry *entry; walk && said < 60 && (entry = walk->getNextObject()); ) {
        IOService *service = OSDynamicCast(IOService, entry);
        if (service && service->getBusyState()) {
            blade_say("blade-stuck driver %s (%s) busy %u\n", service->getName(), service->getMetaClass()->getClassName(), service->getBusyState());
            said++;
        }
    }
    OSSafeReleaseNULL(walk);
}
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
#ifdef BLADE_LAUNCHD
// On the Blade one driver never finished starting (19 December), and everything behind it on IOResources waits too.
// Name it while the text screen is still there, then go on.
static void blade_report_stuck_drivers(void)
{
    unsigned waited = 0;
    while (blade_stuck_drivers(false) && waited < 20) {
        IOSleep(1000);
        waited++;
    }
    if (!blade_stuck_drivers(true)) {
        IOLog("Blade Native 27: all drivers finished starting (%u s)\n", waited);
        return;
    }
    blade_boot_volume();
    IOLog("Blade Native 27: a driver is still starting. PHOTOGRAPH THIS SCREEN. Going on in 45 seconds.\n");
    IOSleep(45000);
}
#endif
#ifdef BLADE_SURFACE
extern "C" bool blade_model_name(char *to, uint32_t size);
#endif
extern "C" void initialize_screen(PE_Video *, unsigned int);
extern "C" void blade_full_speed(void);
extern "C" void blade_first_start(void);
kern_return_t
#ifdef BLADE_ROOT_MOUNT
IOFindBSDRoot(char *name, unsigned int capacity, dev_t *device, u_int32_t *flags)
#else
IOFindBSDRoot(char *, unsigned int, dev_t *, u_int32_t *)
#endif
{
    BladeRoot guard;
    // After the logo (efi/quiet.h): the kernel's own loading bar under it, which Apple's graphics driver would ask for. With text it changes nothing.
    initialize_screen(nullptr, kPEAcquireScreen);
    // AppleEFIRuntime normally does this when NVRAM is ready. It can write firmware
    // variables and is left out, so finish the same steps for the RAM-only copy:
    // platform UUID, and hw.osenvironment, which launchd reads first.
    if (IOPlatformExpert *platform = IOService::getPlatform()) platform->registerNVRAMController(nullptr);
    else panic("Blade Native 27: no platform expert");
#ifdef BLADE_SURFACE
    // The registry's copy of the model (darwin27/model.inc), before any program starts and after the drivers have matched.
    char model[32] = "";
    IOService *board = IOService::getPlatform()->getProvider();
    if (board && blade_model_name(model, sizeof(model))) {
        board->setProperty("model", (void *)model, (unsigned int)strlen(model) + 1);
        board->setProperty("compatible", (void *)model, (unsigned int)strlen(model) + 1);
        board->setName(model);
        IOLog("Blade Native 27: this Mac is called %s\n", model);
    }
    // About This Mac reads the kind of processor here (as SMBIOS type 131 has it on a Mac) and says "Unknown" without it. Only the true kind.
    if (IORegistryEntry *cpus = IORegistryEntry::fromPath("/cpus", gIODTPlane)) {
        const char *brand = cpuid_info()->cpuid_brand_string;
        const uint8_t kind = strnstr(brand, " i7-", 48) ? 7 : strnstr(brand, " i5-", 48) ? 6 : strnstr(brand, " i3-", 48) ? 9 : 0;
        const uint8_t type[2] = { 5, kind };
        if (kind && !cpus->getProperty("cpu-type")) cpus->setProperty("cpu-type", (void *)type, sizeof(type));
        cpus->release();
    }
#endif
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
    // Wait for the volume itself. AppleFileSystemDriver would announce it as
    // boot-uuid-media, but on the Blade it never starts: something ahead of it
    // holds up matching on IOResources.
    OSDictionary *match = IOService::serviceMatching("IOMedia");
    const OSSymbol *key = OSSymbol::withCString("UUID");
    if (!match || !uuid || !key || !IOService::propertyMatching(key,uuid,match))
        panic("Blade Native 27: no UUID matcher");
    key->release();
#ifdef BLADE_VM_DISK
    // Test kernels only: let the volumes appear before anyone asks for them.
    uint32_t wait = 0;
    if (PE_parse_boot_argn("blade-wait", &wait, sizeof(wait))) {
        IOSleep(wait);
        IOLog("Blade Native 27: boot volume request held back %u ms\n", wait);
    }
#endif
    IOService::publishResource("boot-uuid",uuid);
    uuid->release();
    IOService *media = IOService::waitForMatchingService(match,60ULL*kSecondScale);
    match->release();
    if (!media) blade_usb_report();
    if (!media->metaCast("IOMedia")) panic("Blade Native 27: no media");
    // Let the late drivers settle: until nothing has been starting for 0.3 s, at most the three seconds it always was before.
    // The last one is the battery's (2.5 s), which nothing here needs: with the logo no wait at all, as on a Mac. blade-settle=N: at most N x 50 ms.
    char word[8];
    const bool patient = PE_parse_boot_argn("-v", word, sizeof(word));      // Diagnose Mode keeps the long waits
    uint32_t most = patient ? 60 : 0;
    PE_parse_boot_argn("blade-settle", &most, sizeof(most));
    unsigned settled = 0, quiet = 0;
    for (; settled < most && quiet < 6; settled++) {
        quiet = IOService::getServiceRoot()->getBusyState() ? 0 : quiet + 1;
        IOSleep(50);
    }
    IOLog("Blade Native 27: drivers settled after %u ms%s\n", settled * 50, quiet < 6 ? ", some still busy" : "");
    if (patient) blade_boot_volume();
#ifdef BLADE_LAUNCHD
    if (patient) blade_report_stuck_drivers();
#endif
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
#ifdef BLADE_RECOVERY
            guard.rootIsPartition();
#endif
        } else {
            bool usb = node->metaCast("IOUSBHostDevice") != nullptr;
            unsigned vendor = usb ? blade_usb_id(node,"idVendor") : 0;
            unsigned product = usb ? blade_usb_id(node,"idProduct") : 0;
#ifdef BLADE_VM_DISK
            // Test kernels only: let QEMU's USB disk stand in for the Micron bridge.
            if (vendor==0x46f4 && product==1) { vendor = 0x152d; product = 0xf583; }
#endif
            guard.ancestor(node->metaCast("IOMedia") ? id : nullptr,len,usb,vendor,product,node->metaCast("IONVMeController") != nullptr);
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
#ifdef BLADE_DESKTOP
#ifdef BLADE_VM_DISK
    blade_publish_display(false);
#endif
#endif
#if defined(BLADE_SURFACE) && defined(BLADE_LAUNCHD) && !defined(BLADE_RECOVERY)
    // Pure BSD filesystem kexts (msdosfs, exfat) have no IOKitPersonalities, so XNU
    // never starts them at boot even though they are packed in FLAT.BIN. Start them
    // here so lsvfs registers msdos/exfat and "mount -t msdos" works without UserFS.
    {
        static const char *const blade_fs_kexts[] = {
            "com.apple.filesystems.msdosfs",
            "com.apple.filesystems.exfat",
        };
        for (unsigned i = 0; i < sizeof(blade_fs_kexts) / sizeof(blade_fs_kexts[0]); ++i) {
            OSReturn kr = OSKext::loadKextWithIdentifier(blade_fs_kexts[i], false, true);
            IOLog("Blade Native 27: start %s -> 0x%x\n", blade_fs_kexts[i], kr);
            if (OSKext *k = OSKext::lookupKextWithIdentifier(blade_fs_kexts[i])) {
                k->setAutounloadEnabled(false);
                k->release();
            }
        }
    }
#endif
#if defined(BLADE_SURFACE) && defined(BLADE_LAUNCHD) && !defined(BLADE_RECOVERY)
    blade_full_speed();
    blade_first_start();
#endif
    // As Apple's IOFindBSDRoot ends: until this, programs cannot look up any disk.
    IOService::setRootMedia(media);
    media->release();
#if defined(BLADE_SURFACE) && defined(BLADE_LAUNCHD) && !defined(BLADE_RECOVERY)
    // WindowServer waits until the whole device tree is quiet, and the kernel keeps it busy until kernelmanagerd has gone through macOS's add-on
    // drivers: 4 to 5 s in which nothing here starts (2026-12-27). All of ours are in the kernel already, and one that is still starting keeps
    // the tree busy by itself. kernelmanagerd's own call then leaves the count alone (tools/root_mount.py). boot-arg blade-iokit-wait=1: as Apple has it.
    // Only after setRootMedia: when the tree first is quiet, the kernel shows the other disks to programs.
    uint32_t as_apple = patient;
    PE_parse_boot_argn("blade-iokit-wait", &as_apple, sizeof(as_apple));
    if (!as_apple && OSKext::iokitDaemonAvailable() && OSCompareAndSwap(0, 1, &blade_tree_free)) {
        IOService::getServiceRoot()->adjustBusy(-1);
        IOLog("Blade Native 27: the start does not wait for kernelmanagerd\n");
    }
#endif
    return KERN_SUCCESS;
#else
    panic("Blade Native 27: USB ancestry matched, stopped before mount");
#endif
}

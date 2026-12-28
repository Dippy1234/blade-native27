// The firmware's screen as a display for macOS: Apple's IOBootFramebuffer (IOGraphicsFamily) draws on it at its one
// size, with no acceleration. With `metal`, metal/kext's framebuffer takes it instead, tied to the Metal service.
static void blade_publish_display(bool metal)
{
    IOPlatformExpert *platform = IOService::getPlatform();
    PE_Video video = {};
    if (!platform || platform->getConsoleInfo(&video) != kIOReturnSuccess || !video.v_baseAddr ||
        !video.v_rowBytes || !video.v_height) {
        IOLog("Blade Native 27: no screen from the loader\n");
        return;
    }
    static const char *const watched[] = {"IOFramebuffer", "IODisplay", "IOHIDEventDriver"};
    for (const char *name : watched) {
        IOService::addMatchingNotification(gIOFirstPublishNotification, IOService::serviceMatching(name),
            [](void *, void *, IOService *service, IONotifier *) -> bool {
            IOLog("Blade Native 27: %s is up\n", service->getMetaClass()->getClassName());
            return true;
        }, nullptr, nullptr, 0);
    }
    OSDictionary *driver = OSDictionary::withCapacity(6);
    OSArray *drivers = OSArray::withCapacity(1);
    IOPlatformDevice *nub = new IOPlatformDevice;
    if (!driver || !drivers || !nub || !nub->init()) panic("Blade Native 27: no memory for the display");
    static const char *const keys[][2] = {
        {"CFBundleIdentifier", "com.apple.iokit.IOGraphicsFamily"}, {"IOClass", "IOBootFramebuffer"},
        {"IOProviderClass", "IOPlatformDevice"}, {"IONameMatch", "blade-display"},
        {"IOMatchCategory", "IOFramebuffer"},
    };
    for (auto &key : keys) {
        OSString *value = OSString::withCString(key[1]);
        if (!value || !driver->setObject(key[0], value)) panic("Blade Native 27: display personality");
        value->release();
    }
    nub->setName(metal ? "blade-panel" : "blade-display");
    nub->setProperty("AAPL,boot-display", kOSBooleanTrue);
#ifndef BLADE_VM_DISK
    blade_pointer_calls pointer;
    if (metal && blade_pointer_start(&pointer)) nub->setProperty("BladePointer", (void *)&pointer, sizeof(pointer));   // the driver takes it away
    blade_backlight_calls backlight;
    if (metal && blade_backlight_start(&backlight)) nub->setProperty("BladeBacklight", (void *)&backlight, sizeof(backlight));
    if (metal) {
        blade_screen_rest_start();
        blade_dark_start();
    }
    uint64_t (*vbl)(uint64_t, bool) = nullptr;
    if (metal && blade_vbl_start(&vbl)) nub->setProperty("BladeVBL", (void *)&vbl, sizeof(vbl));
    const uint8_t *edid = metal ? blade_panel_start() : nullptr;
    // For a colour profile. Not as macOS's IODisplayEDID: the display would get another identity, and touch belongs to the one it has.
    if (edid) nub->setProperty("BladePanelEDID", (void *)(uintptr_t)edid, EDID_BLOCK);
#endif
    IODeviceMemory *memory = IODeviceMemory::withRange(video.v_baseAddr & ~3ULL,
        (IOByteCount)video.v_rowBytes * video.v_height);
    OSArray *ranges = memory ? OSArray::withObjects((const OSObject **)&memory, 1) : nullptr;
    if (!ranges) panic("Blade Native 27: display memory");
    nub->setDeviceMemory(ranges);
    ranges->release();
    memory->release();
    if (!metal && (!drivers->setObject(driver) || !gIOCatalogue->addDrivers(drivers, true))) {
        IOLog("Blade Native 27: display personality refused\n");
    }
    if (nub->attach(platform)) {
#ifndef BLADE_VM_DISK
        // A second parent: About and System Information name the graphics by the screens found below its chip. The first parent stays
        // the platform, so the panel's path, which macOS remembers its settings by, does not change.
        IOService *chip = metal && blade_gpu_service ? blade_gpu_service->getProvider() : nullptr;
        if (chip && !nub->attach(chip)) IOLog("Blade Native 27: the screen is not listed under the graphics\n");
#endif
        nub->registerService();
        IOLog("Blade Native 27: screen %lux%lu, %lu bits, at %#llx\n", video.v_width, video.v_height, video.v_depth,
            (unsigned long long)video.v_baseAddr);
    }
    nub->release();
    drivers->release();
    driver->release();
}

#ifndef BLADE_VM_DISK
// When the Data volume is there and before WindowServer starts (darwin27/boot_log.inc).
extern "C" void blade_screen_publish(bool metal);
extern "C" void blade_screen_publish(bool metal)
{
    blade_publish_display(metal);
    blade_say("blade-screen: %s\n", metal ? "drawn by the GPU" : "drawn in software");
}
#endif

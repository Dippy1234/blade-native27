// About This Mac (System Information): the owner's own words for the computer's name and the serial number, in that window only. Nothing else changes:
// what macOS, other programs or Apple's servers read stays as it is. Off unless set:
//   defaults write -g BladeComputerName "Surface Laptop Studio"        defaults write -g BladeSerialLabel "ANY TEXT"
#pragma once
#import <AppKit/AppKit.h>                    // for the names only: AppKit is not linked, most programs with this driver have no windows
#import <IOKit/IOKitLib.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

static NSString *bladeAboutWords(CFStringRef key) {
    id v = CFBridgingRelease(CFPreferencesCopyValue(key, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
    return [v isKindOfClass:NSString.class] && [v length] && [v length] <= 60 ? v : nil;
}
static NSDictionary<NSString *, NSString *> *bladeAboutSwap;       // what macOS shows: what is shown instead
static void (*bladeAboutWas)(id, SEL, id);
static void bladeAboutSet(id self, SEL s, id text) {
    NSString *other = [text isKindOfClass:NSString.class] ? bladeAboutSwap[text] : nil;
    bladeAboutWas(self, s, other ?: text);
}
static void bladeAboutWalk(NSView *v) {
    if ([v isKindOfClass:objc_getClass("NSTextField")]) { NSString *s = ((NSTextField *)v).stringValue; if (bladeAboutSwap[s]) ((NSTextField *)v).stringValue = s; }
    for (NSView *w in v.subviews) bladeAboutWalk(w);
}
static void bladeAboutStart(void) {
    const char *name = getprogname();
    if (!name || strcmp(name, "System Information")) return;
    @autoreleasepool {
        NSMutableDictionary *swap = [NSMutableDictionary dictionary];
        NSString *computer = bladeAboutWords(CFSTR("BladeComputerName")), *serial = bladeAboutWords(CFSTR("BladeSerialLabel"));
        void *info = dlopen("/System/Library/PrivateFrameworks/AppleSystemInfo.framework/AppleSystemInfo", RTLD_LAZY);
        CFStringRef (*model)(Boolean) = info ? (CFStringRef (*)(Boolean))dlsym(info, "ASI_CopyComputerModelName") : NULL;
        NSString *shown = model ? CFBridgingRelease(model(false)) : nil;
        if (computer && shown.length) swap[shown] = computer;
        CFStringRef (*number)(void) = info ? (CFStringRef (*)(void))dlsym(info, "ASI_CopyFormattedSerialNumber") : NULL;
        io_service_t board = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOPlatformExpertDevice"));
        CFTypeRef own = board ? IORegistryEntryCreateCFProperty(board, CFSTR("IOPlatformSerialNumber"), kCFAllocatorDefault, 0) : NULL;
        NSString *none = !own && number ? CFBridgingRelease(number()) : nil;        // "Unavailable"; a computer with a real number keeps it
        if (own) CFRelease(own);
        if (board) IOObjectRelease(board);
        if (serial && none.length) swap[none] = serial;
        if (!swap.count) return;
        bladeAboutSwap = swap;
        dispatch_async(dispatch_get_main_queue(), ^{               // the window may be there already: this driver comes with the first drawing
            Class field = objc_getClass("NSTextField");
            Method m = field ? class_getInstanceMethod(field, @selector(setStringValue:)) : NULL;
            if (!m || bladeAboutWas) return;
            bladeAboutWas = (void (*)(id, SEL, id))method_getImplementation(m);
            if (!class_addMethod(field, @selector(setStringValue:), (IMP)bladeAboutSet, method_getTypeEncoding(m))) method_setImplementation(m, (IMP)bladeAboutSet);
            NSApplication *app = [objc_getClass("NSApplication") performSelector:@selector(sharedApplication)];
            for (NSWindow *w in app.windows) if (w.contentView) bladeAboutWalk(w.contentView);
        });
    }
}

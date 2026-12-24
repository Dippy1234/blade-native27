// Apple's software OpenGL renderer cannot take a view that has no size yet. It locks the window's picture, there is none, and unlocks it all the
// same: QuartzCore ends the program ("CABackStoreIsUpdating_ (b)"), or the lock stays and the next resize waits for ever. Bambu Studio makes its 3D
// view on a hidden page and hits this at every start. So a view is given to OpenGL only once it has a size; until then update and flushBuffer do nothing.
// Only NSOpenGLContext is touched, and a view with a size goes the usual way.
#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/message.h>
#import <objc/runtime.h>

static struct { void (*update)(id, SEL), (*flush)(id, SEL), (*setView)(id, SEL, id), (*current)(id, SEL), (*clear)(id, SEL); id (*view)(id, SEL); } bladeGL;
static char bladeGLWaits;                       // on the context: a weak table with the view that has no size yet

static id bladeGLWaiting(id context) { return [(NSHashTable *)objc_getAssociatedObject(context, &bladeGLWaits) anyObject]; }
static void bladeGLWait(id context, id view) {
    NSHashTable *t = nil;
    if (view) { t = [NSHashTable weakObjectsHashTable]; [t addObject:view]; }
    objc_setAssociatedObject(context, &bladeGLWaits, t, OBJC_ASSOCIATION_RETAIN);
}
static bool bladeGLEmpty(id view) {
    if (!view) return false;                    // no view at all: AppKit's own case
#if defined(__x86_64__)
    const CGRect r = ((CGRect (*)(id, SEL))objc_msgSend_stret)(view, sel_registerName("bounds"));
#else
    const CGRect r = ((CGRect (*)(id, SEL))objc_msgSend)(view, sel_registerName("bounds"));
#endif
    return !(r.size.width >= 1 && r.size.height >= 1);
}
// True: there is something to draw into (the waiting view is attached first if it has a size by now).
static bool bladeGLReady(id context) {
    if (id view = bladeGLWaiting(context)) {
        if (bladeGLEmpty(view)) return false;
        bladeGLWait(context, nil);
        bladeGL.setView(context, sel_registerName("setView:"), view);
    }
    return !bladeGLEmpty(bladeGL.view(context, sel_registerName("view")));
}
static void bladeGLSetView(id self, SEL which, id view) {
    if (bladeGLEmpty(view)) { bladeGLWait(self, view); return; }
    bladeGLWait(self, nil);
    bladeGL.setView(self, which, view);
}
static id bladeGLView(id self, SEL which) { id view = bladeGLWaiting(self); return view ?: bladeGL.view(self, which); }
static void bladeGLUpdate(id self, SEL which) { if (bladeGLReady(self)) bladeGL.update(self, which); }
static void bladeGLFlush(id self, SEL which) { if (bladeGLReady(self)) bladeGL.flush(self, which); }
static void bladeGLCurrent(id self, SEL which) { (void)bladeGLReady(self); bladeGL.current(self, which); }
static void bladeGLClear(id self, SEL which) { bladeGLWait(self, nil); bladeGL.clear(self, which); }

static void bladeGLStart(void) {
    Class c = objc_getClass("NSOpenGLContext"); // AppKit's; not there in programs without windows
    if (!c || bladeGL.update) return;
    struct { const char *name; IMP ours; IMP *was; } all[] = {
        {"view", (IMP)bladeGLView, (IMP *)&bladeGL.view}, {"clearDrawable", (IMP)bladeGLClear, (IMP *)&bladeGL.clear},
        {"makeCurrentContext", (IMP)bladeGLCurrent, (IMP *)&bladeGL.current}, {"flushBuffer", (IMP)bladeGLFlush, (IMP *)&bladeGL.flush},
        {"setView:", (IMP)bladeGLSetView, (IMP *)&bladeGL.setView}, {"update", (IMP)bladeGLUpdate, (IMP *)&bladeGL.update},
    };
    for (auto &one : all) if (!class_getInstanceMethod(c, sel_registerName(one.name))) return;
    for (auto &one : all) *one.was = method_getImplementation(class_getInstanceMethod(c, sel_registerName(one.name)));
    for (auto &one : all) method_setImplementation(class_getInstanceMethod(c, sel_registerName(one.name)), one.ours);
}

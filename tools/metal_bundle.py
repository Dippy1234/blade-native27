"""Metal for the Blade: the kernel service (metal/kext) and the plugin bundle it names, BladeMetal.bundle.

The plugin is the owner's XnuCpuMetal (xnulinux, read only) with the names below changed, so that it opens Mesa's Intel
driver on BladeGPU. The installed XnuCpuMetal.bundle is not touched. private/metal holds its two libraries, pinned.
"""
import hashlib,os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

HOSTED=Path.home()/'xnulinux'
SOURCE=HOSTED/'gpu/xnu-cpu-metal/src/xnu-cpu-metal-bundle'
CXX=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'
SDK=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'
BUNDLE='/Library/GPUBundles/BladeMetal.bundle/Contents'
LIBRARIES={'libxnu_m2v.dylib':'d5504781b28c8d7a','libvulkan.1.dylib':'244e2bc9878df655'}
# What goes into the kernel's pack instead of the first: our own faster build (tools/m2v_build.sh, small blocks in its source). A kernel lays its pack
# out whenever another version started before it, so anything newer that only an installer put in place is lost then (27 Dec 2026, after the stick).
OURS=('private/metal/ours/libxnu_m2v.dylib','015fc9761a5f3756')
PLUGIN=(('/Frameworks/libvulkan_virtio.dylib','/Frameworks/libvulkan_intel.dylib',1),
        ('IOServiceMatching("XnuDrm")','IOServiceMatching("BladeGPU")',1),
        ('IOServiceMatching("XnuCpuMetalAccelerator")','IOServiceMatching("BladeMetalAccelerator")',3))
# The video decoder on the chip (video/plugin): offered to macOS in the two programs that decode for others, Safari's graphics program and the
# shared helper. Behind the device and on another thread, as VideoToolbox may be loading us. Without the file (it is no part of the kernel): nothing.
PLUGIN+=(('    std::string loader = contentsDir.empty() ? "libvulkan.1.dylib" : (contentsDir + "/Frameworks/libvulkan.1.dylib");\n',r"""    static dispatch_once_t bladeVideoOnce;
    dispatch_once(&bladeVideoOnce, ^{
        const char *me = getprogname();
        if (contentsDir.empty() || !me || (strcmp(me, "com.apple.WebKit.GPU") && strcmp(me, "VTDecoderXPCService"))) return;
        const std::string video = contentsDir + "/Frameworks/BladeVideo.dylib";
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            if (access(video.c_str(), R_OK)) return;
            void *lib = dlopen(video.c_str(), RTLD_NOW | RTLD_LOCAL);
            auto offer = lib ? (int (*)(void))dlsym(lib, "BladeVideo_Register") : nullptr;
            const int r = offer ? offer() : -1;
            os_log(OS_LOG_DEFAULT, "blade-video: offered in %{public}s: %d %{public}s", getprogname(), r, offer ? "" : (dlerror() ?: "?"));
        });
    });
    std::string loader = contentsDir.empty() ? "libvulkan.1.dylib" : (contentsDir + "/Frameworks/libvulkan.1.dylib");
""",1),)
# CoreDisplay (26B131) keeps "this colour step is done by the GPU" from one picture to the next: after one picture that fell
# back, all the later ones get an extra pass over the whole screen, until the screen's colour space changes. WindowServer
# logs that state (blade-pipe:), and gives the steps back to the display as CoreDisplay itself does after such a change
# (UpdateTargetStateColorProcessing). Its own check of what the display can do then decides again, so a real need for the
# pass stays. At most 12 times, a second apart. blade-pass=0 (boot-arg): only log. Any other CoreDisplay: nothing.
PLUGIN+=(('static void xcmScreenSend(',r"""static bool bladeRead(uint64_t from, void *to, size_t size) {
    mach_vm_size_t got = 0;
    return from > 0x100000000ull && !(from & 3) && mach_vm_read_overwrite(mach_task_self(), from, size, (mach_vm_address_t)to, &got) == KERN_SUCCESS && got == size;
}
static void bladePipeLook() {
    static bool pipeDebug = false;
    static dispatch_once_t wantOnce;
    dispatch_once(&wantOnce, ^{ pipeDebug = getenv("BLADE_PIPE_DEBUG") != nullptr; });
    if (!pipeDebug) return;
    static const uint64_t kImage = 0x7ff8078a0000, kCommit = 0x7ff807963ea8, kCommitEnd = kCommit + 15972;
    static const uint64_t kPass = 0x7ff80795e542, kPassReturn = 0x7ff8079637be;        // RunFullDisplayPipe, its call in RunGPUDisplayPipe
    static uint64_t slide = 0, pipe = 0;
    static pthread_t thread;
    static unsigned said = 0, passes = 0, pictures = 0, lists = 0;
    static uint32_t before[40];
    if (!xcmIsWindowServer()) return;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        for (uint32_t i = 0; i < _dyld_image_count(); i++) {
            const char *name = _dyld_get_image_name(i);
            const size_t size = name ? strlen(name) : 0;
            if (size < 12 || strcmp(name + size - 12, "/CoreDisplay")) continue;
            const uint64_t by = (uint64_t)_dyld_get_image_header(i) - kImage;
            uint8_t call[5] = {};
            int32_t to = 0;
            memcpy(call, (const void *)(kPassReturn + by - 5), 5);
            memcpy(&to, call + 1, 4);
            if (call[0] == 0xe8 && kPassReturn + to == kPass) slide = by;
        }
        fprintf(stderr, "blade-pipe: CoreDisplay %s\\n", slide ? "known" : "not the one it knows");
    });
    if (!slide) return;
    if (++lists % 500 == 0 && lists <= 20000) fprintf(stderr, "blade-pipe: %u command lists, %u passes\\n", lists, passes);
    const uint64_t top = (uint64_t)pthread_get_stackaddr_np(pthread_self()), bottom = top - pthread_get_stacksize_np(pthread_self());
    uint64_t frame = (uint64_t)__builtin_frame_address(0), found = 0;
    bool inside = false;
    for (int i = 0; i < 40 && frame > bottom && frame + 16 <= top && !(frame & 7); i++) {
        const uint64_t next = ((uint64_t *)frame)[0], back = ((uint64_t *)frame)[1] - slide;
        if (back == kPassReturn) found = ((uint64_t *)frame)[-2];       // RunGPUDisplayPipe's r14: the DisplayPipe
        if (back >= kCommit && back < kCommitEnd) inside = true;
        if (next <= frame) break;
        frame = next;
    }
    if (found) {
        if (pipe && pipe != found) return;
        pipe = found;
        thread = pthread_self();
        passes++;
    } else if (!pipe || inside || !pthread_equal(thread, pthread_self())) return;
    else pictures++;
    uint64_t wanted = 0, shown = 0;
    uint32_t now[40] = {};
    if (!bladeRead(pipe + 0x738, &wanted, 8) || !bladeRead(pipe + 0x610, &shown, 8) || !bladeRead(wanted, now, 0x60) || !bladeRead(shown + 0x28, now + 24, 0x38) ||
        !bladeRead(pipe + 0x2b0, now + 38, 4) || !bladeRead(pipe + 0x914, now + 39, 4)) return;
    uint8_t forced[2] = {};
    forced[0] = *(const uint8_t *)(pipe + 0x290);
    forced[1] = *(const uint8_t *)(pipe + 0x940);
    if (found && said < 60 && memcmp(before, now, sizeof(now))) {
        memcpy(before, now, sizeof(now));
        said++;
        fprintf(stderr, "blade-pipe: pass %u, other lists %u, mode %u, reasons %#x, forced %u %u, first %u %u %u, steps %u/%x %u/%x %u/%x %u/%x %u/%x, shown %u/%x %u/%x %u/%x %u/%x %u/%x\\n",
                passes, pictures, now[38], now[39], forced[0], forced[1], now[1], now[4], now[7], now[10], now[11], now[13], now[14], now[16], now[17], now[19], now[20], now[22], now[23],
                now[24], now[25], now[27], now[28], now[30], now[31], now[33], now[34], now[36], now[37]);
        uint64_t at = 0, plane[6] = {};                                 // what CoreDisplay kept of the screen's description
        uint32_t flags[3] = {};
        if (bladeRead(pipe + 0x68, &at, 8) && bladeRead(at + 0xb0, &at, 8) && bladeRead(at + 0x90, &at, 8) && bladeRead(at + 0x78, plane, sizeof(plane)))
            for (int i = 0; i < 3; i++) if (plane[2 * i]) bladeRead(plane[2 * i + 1], flags + i, 4);
        fprintf(stderr, "blade-pipe: entries linearization %llu/%x, gamma %llu/%x, matrix %llu/%x\\n", plane[0], flags[0], plane[2], flags[1], plane[4], flags[2]);
    }
}
static void xcmScreenSend(""".replace('\\\\n','\\n'),1),
    ('    [self _writeTwinsBack];\n    if (_handle) {','    [self _writeTwinsBack];\n    bladePipeLook();\n    if (_handle) {',1),
    ('dispatch_queue_create("xcm.cb.wait", DISPATCH_QUEUE_CONCURRENT)',
     'dispatch_queue_create("xcm.cb.wait", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_CONCURRENT, QOS_CLASS_USER_INTERACTIVE, 0))',1))
# A desktop larger than the panel (BladePanel's own scaled sizes): the kernel shows only pictures of exactly the panel's size,
# so WindowServer's finished picture is drawn into one, smoothly, by the GPU. The panel's own size: nothing changes.
PLUGIN+=(('static void xcmPresentNow(IOSurfaceRef surf, uint32_t why) {      // on the present queue\n',r"""#include "touch_size.h"
// The size of the picture on the screen, for macOS's touch code (touch/touch_size.h). On the present queue.
static void bladeTouchSize(size_t width, size_t height) {
    static dispatch_once_t once;
    if (!xcmIsWindowServer()) return;
    gBladePicture.store((uint64_t)width << 32 | (uint32_t)height, std::memory_order_relaxed);
    dispatch_once(&once, ^{
        const bool wanted = bladeTouchWanted();
        gBladeLook = bladeLookTurned;
        const int done = wanted ? bladeGeometryInstall(objc_getClass("WSDisplayRenderSpace")) : 0;
        os_log(OS_LOG_DEFAULT, "BladeMetal: touch size %zux%zu: %{public}s", width, height, done ? "in place" : wanted ? "this macOS is different" : "off");
    });
}
static id bladeAnyDevice();
// How the laptop's screen and the outside ones are turned (IOGraphics keeps it as IOFBTransform), read again at most every 250 ms.
static std::atomic<bool> gBladeAnyTurned{false};
static uint32_t bladeTurnOf(const char *service) {
    uint32_t all = 0;
    io_iterator_t each = 0;
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching(service), &each) != KERN_SUCCESS) return 0;
    for (io_service_t one; (one = IOIteratorNext(each)); IOObjectRelease(one)) {
        uint32_t is = 0;
        CFTypeRef value = IORegistryEntryCreateCFProperty(one, CFSTR("IOFBTransform"), kCFAllocatorDefault, 0);
        if (value && CFGetTypeID(value) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)value, kCFNumberSInt32Type, &is);
        if (value) CFRelease(value);
        all |= is & 0x70;
    }
    IOObjectRelease(each);
    return all;
}
static void bladeLookTurned() {
    static std::atomic<uint64_t> read{0};
    const uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    uint64_t last = read.load(std::memory_order_relaxed);
    if (now - last < 250000000ull || !read.compare_exchange_strong(last, now, std::memory_order_relaxed)) return;
    const uint32_t own = bladeTurnOf("XnuAppleIntelFramebuffer"), others = bladeTurnOf("BladeOutsideFramebuffer");
    if (own != gBladeTurn.exchange(own, std::memory_order_relaxed)) os_log(OS_LOG_DEFAULT, "BladeMetal: the laptop's screen is turned, %#x", own);
    gBladeAnyTurned.store(own || others, std::memory_order_relaxed);
}
static std::atomic<uint32_t> gBladeFitted[3];
static bool bladeIsFitted(IOSurfaceRef surf) {
    const uint32_t sid = surf ? IOSurfaceGetID(surf) : 0;
    for (auto &f : gBladeFitted) if (sid && f.load(std::memory_order_relaxed) == sid) return true;
    return false;
}
// On one thread. The surface to show, owned by this function; nil: it could not be done.
static IOSurfaceRef bladeFit(IOSurfaceRef surf, uint32_t width, uint32_t height) {
    static IOSurfaceRef fitted[3];
    static id<MTLTexture> into[3];
    static id<MTLRenderPipelineState> pipeline;
    static id<MTLCommandQueue> queue;
    static NSMutableDictionary<NSNumber *, id<MTLTexture>> *from;
    static uint32_t turn = 0, failures = 0;
    if (failures > 20) return nullptr;
    @autoreleasepool {
        id<MTLDevice> device = (id<MTLDevice>)bladeAnyDevice();
        if (!device) return nullptr;
        NSError *error = nil;
        if (!pipeline) {
            NSString *source = @"#include <metal_stdlib>\nusing namespace metal;\n"
                "struct V { float4 at [[position]]; };\n"
                "vertex V fit_v(uint i [[vertex_id]]) { float2 q = float2((i << 1) & 2, i & 2); return { float4(q * 2 - 1, 0, 1) }; }\n"
                "fragment float4 fit_f(V in [[stage_in]], texture2d<float> t [[texture(0)]], constant float2 &one [[buffer(0)]]) {\n"
                "  constexpr sampler s(coord::normalized, address::clamp_to_edge, filter::linear);\n"
                "  float2 p = in.at.xy * one, d = one * 0.25;\n"
                "  float4 c = t.sample(s, p + float2(-d.x, -d.y)) + t.sample(s, p + float2(d.x, -d.y)) +\n"
                "             t.sample(s, p + float2(-d.x, d.y)) + t.sample(s, p + float2(d.x, d.y));\n"
                "  return float4(c.rgb * 0.25, 1); }\n";
            id<MTLLibrary> library = [device newLibraryWithSource:source options:nil error:&error];
            MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
            desc.vertexFunction = [library newFunctionWithName:@"fit_v"];
            desc.fragmentFunction = [library newFunctionWithName:@"fit_f"];
            desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
            if (desc.vertexFunction && desc.fragmentFunction) pipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
            queue = [device newCommandQueue];
            from = [NSMutableDictionary dictionary];
            for (int i = 0; i < 3; i++) {
                if (!fitted[i]) fitted[i] = IOSurfaceCreate((__bridge CFDictionaryRef)@{(id)kIOSurfaceWidth: @(width), (id)kIOSurfaceHeight: @(height),
                    (id)kIOSurfaceBytesPerElement: @4, (id)kIOSurfaceBytesPerRow: @((width * 4 + 63) & ~63u), (id)kIOSurfacePixelFormat: @((uint32_t)'BGRA')});
                if (!fitted[i]) continue;
                gBladeFitted[i].store(IOSurfaceGetID(fitted[i]), std::memory_order_relaxed);
                MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:width height:height mipmapped:NO];
                d.usage = MTLTextureUsageRenderTarget;
                into[i] = [device newTextureWithDescriptor:d iosurface:fitted[i] plane:0];
            }
            os_log(OS_LOG_DEFAULT, "BladeMetal: larger desktop fitted to %ux%u: %{public}s", width, height, pipeline ? "ready" : error.description.UTF8String ?: "?");
        }
        const uint32_t format = IOSurfaceGetPixelFormat(surf);
        NSNumber *key = @(IOSurfaceGetID(surf));
        id<MTLTexture> picture = from[key];
        if (!picture && (format == 'BGRA' || format == 'l10r')) {
            if (from.count >= 4) [from removeAllObjects];       // the screen's surfaces were made anew
            MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format == 'BGRA' ? MTLPixelFormatBGRA8Unorm : MTLPixelFormatBGR10A2Unorm
                width:IOSurfaceGetWidth(surf) height:IOSurfaceGetHeight(surf) mipmapped:NO];
            d.usage = MTLTextureUsageShaderRead;
            picture = [device newTextureWithDescriptor:d iosurface:surf plane:0];
            if (picture) from[key] = picture;
        }
        turn = (turn + 1) % 3;
        id<MTLCommandBuffer> commands = pipeline && picture && into[turn] ? [queue commandBuffer] : nil;
        if (commands) {
            MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
            pass.colorAttachments[0].texture = into[turn];
            pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            const float one[2] = {1.0f / width, 1.0f / height};
            id<MTLRenderCommandEncoder> enc = [commands renderCommandEncoderWithDescriptor:pass];
            [enc setRenderPipelineState:pipeline];
            [enc setFragmentTexture:picture atIndex:0];
            [enc setFragmentBytes:one length:sizeof(one) atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [enc endEncoding];
            [commands commit];
            [commands waitUntilCompleted];
            if (enc && commands.status == MTLCommandBufferStatusCompleted) { failures = 0; return fitted[turn]; }
        }
        failures++;
        os_log_error(OS_LOG_DEFAULT, "BladeMetal: a larger desktop's picture (format %#x) was not fitted: %{public}s", format, xm2v_last_error() ?: "?");
        return nullptr;
    }
}
extern "C" __attribute__((visibility("default"))) IOSurfaceRef blade_fit_for_test(IOSurfaceRef surf, uint32_t w, uint32_t h) { return bladeFit(surf, w, h); }
static uint32_t bladePanelSize() {      // width << 16 | height; 0: not known
    static uint32_t size = 0;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        io_service_t panel = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("XnuAppleIntelFramebuffer"));
        if (!panel) return;
        CFTypeRef value = IORegistryEntryCreateCFProperty(panel, CFSTR("BladePanelSize"), kCFAllocatorDefault, 0);
        if (value && CFGetTypeID(value) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)value, kCFNumberSInt32Type, &size);
        if (value) CFRelease(value);
        IOObjectRelease(panel);
    });
    return size;
}
// The size that is on (BladePanel's tellSize), read again at most every 250 ms; width << 16 | height, 0: not known.
static uint32_t bladeScreenSize() {
    static std::atomic<uint64_t> read{0};
    static std::atomic<uint32_t> size{0};
    static io_service_t panel = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("XnuAppleIntelFramebuffer"));
    const uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    if (!panel || now - read.load(std::memory_order_relaxed) < 250000000ull) return size.load(std::memory_order_relaxed);
    read.store(now, std::memory_order_relaxed);
    uint32_t is = 0;
    CFTypeRef value = IORegistryEntryCreateCFProperty(panel, CFSTR("BladeScreenSize"), kCFAllocatorDefault, 0);
    if (value && CFGetTypeID(value) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)value, kCFNumberSInt32Type, &is);
    if (value) CFRelease(value);
    if (is && is != size.exchange(is, std::memory_order_relaxed)) {
        if (gBladePicture.load(std::memory_order_relaxed)) gBladePicture.store((uint64_t)(is >> 16) << 32 | (is & 0xffff), std::memory_order_relaxed);
        os_log(OS_LOG_DEFAULT, "BladeMetal: the screen is %ux%u, frames %{public}s", is >> 16, is & 0xffff, is > bladePanelSize() ? "waited for" : "not waited for");
    }
    return size.load(std::memory_order_relaxed);
}
// A desktop larger than the panel: CoreDisplay shrinks each picture itself, and the copies put off (-_oweTwin:) or not waited
// for then show older pictures (seen as flicker; gone with xnu-cpu-metal-wait-frames, 2026-12-21). Every frame is waited for.
// The same goes for a turned screen: CoreDisplay turns each picture itself.
static bool bladeLargerDesktop() {
    const uint32_t panel = bladePanelSize();
    if (!panel || !xcmIsWindowServer()) return false;
    bladeLookTurned();
    return bladeScreenSize() > panel || gBladeAnyTurned.load(std::memory_order_relaxed);
}
// Turned or larger pictures are drawn while the chip still works on the last (120 instead of 77 to 89 a second; the owner saw no flicker,
// 2026-12-28). Off while /var/tmp/blade-apart exists (looked for every 250 ms).
static bool bladeTogether() {
    static std::atomic<uint64_t> read{0};
    static std::atomic<bool> on{true};
    const uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    if (now - read.load(std::memory_order_relaxed) > 250000000ull) {
        read.store(now, std::memory_order_relaxed);
        on.store(access("/var/tmp/blade-apart", F_OK) != 0, std::memory_order_relaxed);
    }
    return on.load(std::memory_order_relaxed);
}
// Big enough for a whole screen, either way up: only this program and the display driver read it.
static bool bladeScreenful(IOSurfaceRef surf) {
    const uint32_t panel = bladePanelSize();
    const size_t w = IOSurfaceGetWidth(surf), h = IOSurfaceGetHeight(surf), a = panel >> 16, b = panel & 0xffff;
    return panel && ((w >= a && h >= b) || (w >= b && h >= a));
}
static bool gBladeSwapsItself;          // on the present queue: CoreDisplay shows its frames itself, ours are thrown away
static void xcmPresentNow(IOSurfaceRef surf, uint32_t why) {      // on the present queue
    if (const uint32_t panel = bladePanelSize()) {
        const uint32_t w = panel >> 16, h = panel & 0xffff;
        const size_t sw = IOSurfaceGetWidth(surf), sh = IOSurfaceGetHeight(surf);
        if (sw >= w && sh >= h && llabs((long long)sw * h - (long long)sh * w) <= (long long)sw + w) {
            const uint32_t is = bladeScreenSize();
            bladeTouchSize(is ? is >> 16 : sw, is ? is & 0xffff : sh);
        }
        // Larger, and of the panel's shape: a window's surface is neither shown nor worth the work.
        if (!gBladeSwapsItself && sw > w && sh > h && llabs((long long)sw * h - (long long)sh * w) <= (long long)sw + w) {
            if (IOSurfaceRef fit = bladeFit(surf, w, h)) surf = fit;
        }
    }
""",1),
    ('    IOConnectCallStructMethod(sConn, 8, in, sizeof(in), nullptr, nullptr);\n',"""    const bool before = gBladeSwapsItself;
    gBladeSwapsItself = IOConnectCallStructMethod(sConn, 8, in, sizeof(in), nullptr, nullptr) == kIOReturnNotReady;
    if (before && !gBladeSwapsItself) xcmPresentNow(surf, why);        // it no longer does: this one in the panel's size
""",1),
    ('if (sWaitFrames.load(std::memory_order_relaxed)) return NO;',"""if (sWaitFrames.load(std::memory_order_relaxed)) return NO;
    if (bladeLargerDesktop()) return bladeTogether() && bladeScreenful(_iosurface);""",1),
    # Turned or larger: CoreDisplay draws the desktop, then turns or shrinks it in a command buffer of its own. No copy is put off then (that showed older
    # pictures), and two command buffers make one picture, so the one before the previous is waited for.
    ('    if (_screenCopy && !_drawsMore && _displayOnly && twins.count == 1 &&','    if (_screenCopy && !_drawsMore && _displayOnly && twins.count == 1 && !bladeLargerDesktop() &&',1),
    ('static XcmCommandBuffer *gDisplayFrameLast, *gDisplayFramePrevious;','static XcmCommandBuffer *gDisplayFrameLast, *gDisplayFramePrevious, *gBladeFrameBefore;',1),
    ('        gDisplayFramePrevious = gDisplayFrameLast;\n','        gBladeFrameBefore = gDisplayFramePrevious;\n        gDisplayFramePrevious = gDisplayFrameLast;\n',1),
    ('        if (gDisplayFrameLast == self) previous = gDisplayFramePrevious;\n','        if (gDisplayFrameLast == self) previous = bladeLargerDesktop() ? gBladeFrameBefore : gDisplayFramePrevious;\n',1),
    ('return xcmIsWindowServer() && tex->_iosurface &&','return xcmIsWindowServer() && tex->_iosurface && !bladeIsFitted(tex->_iosurface) &&',1),
    ('/* ======================== Bundle Principal Class ======================== */\n',"""static id bladeAnyDevice() {
    std::lock_guard<std::mutex> opening(gDevicesOpenLock);
    return gDevicesByRegID.empty() ? nil : gDevicesByRegID.begin()->second;
}

/* ======================== Bundle Principal Class ======================== */
""",1),
    # Out of graphics memory for a moment: wait for some (10 s at most) before giving the program up.
    ("""            Xm2vDevice *d = xm2v_device_open_direct(loader.c_str(), directPfn, icdJson.c_str(), cache.c_str());
            xcmSetOpenSlot(driverHandle, 0);
            if (!d) {
""","""            Xm2vDevice *d = xm2v_device_open_direct(loader.c_str(), directPfn, icdJson.c_str(), cache.c_str());
            for (int again = 0; !d && again < 40; again++) {
                const char *why = xm2v_last_error();
                if (!why || (!strstr(why, "OutOfMemory") && !strstr(why, "VkResultCode(-2)"))) break;
                if (!again) os_log_error(OS_LOG_DEFAULT, "BladeMetal: no graphics memory for %{public}s, waiting", getprogname());
                usleep(250000);
                d = xm2v_device_open_direct(loader.c_str(), directPfn, icdJson.c_str(), cache.c_str());
            }
            xcmSetOpenSlot(driverHandle, 0);
            if (!d) {
""",1))
# A window's picture (CAMetalLayer) is asked for with usage 0, "unknown: anything". It was made for reading and drawing only, and said so; Core Image
# then refuses to write to it ("texture usage must include MTLTextureUsageShaderWrite": Photo Booth without video). Now writing is part of "anything",
# for the formats the chip can write. A later user in the same program that only reads or draws gets that same texture, as its state on the chip is
# known to that one only. WindowServer never asks so, and is left out.
PLUGIN+=(("""    if (!xd || !desc) return nil;
    // Two-plane YCbCr IOSurface formats""","""    if (!xd || !desc) return nil;
    if (surface && desc.usage == MTLTextureUsageUnknown && desc.sampleCount <= 1 && xcmSharedSurfaceFormat(desc.pixelFormat) &&
        desc.pixelFormat != MTLPixelFormatBGRA8Unorm_sRGB && !xcmIsWindowServer()) {
        desc = [desc copy];
        desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite | MTLTextureUsageRenderTarget;
    }
    // Two-plane YCbCr IOSurface formats""",1),
    ("""            if (live && live->_iosurface == surface && live->_buffer == backing) return live;
""","""            if (live && live->_iosurface == surface && live->_buffer == backing) return live;
            if (!(desc.usage & ~(MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget))) {
                live = [gSurfaceTextureCache objectForKey:[xcmSurfaceTextureKey(desc, surface, plane) stringByAppendingFormat:@"/in place/%lu",
                        (unsigned long)MTLTextureUsageShaderWrite]];
                if (live && live->_iosurface == surface && live->_buffer == backing) return live;
            }
""",1))
# macOS marks a window's picture in its description (isDrawable), and Core Image asks the texture: it then draws the right way up. Without that answer
# Photo Booth's video was upside down. A texture that is shared with an earlier user becomes the window's from then on.
PLUGIN+=(('    MTLTextureUsage _usage;\n','    MTLTextureUsage _usage;\n    BOOL _bladeDrawable;\n',1),
    ('        _usage = desc.usage;\n','        _usage = desc.usage;\n        _bladeDrawable = bladeForWindow(desc);\n',1),
    ('- (BOOL)isDrawable { return NO; }\n','- (BOOL)isDrawable { return _bladeDrawable; }\n',1),
    ('@implementation XcmTexture\n',"""static BOOL bladeForWindow(MTLTextureDescriptor *desc) {
    static const SEL ask = sel_registerName("isDrawable");
    return [desc respondsToSelector:ask] && ((BOOL (*)(id, SEL))objc_msgSend)(desc, ask);
}
@implementation XcmTexture
""",1),
    ("""            if (live && live->_iosurface == surface && live->_buffer == backing) return live;
            if (!(desc.usage""","""            if (live && live->_iosurface == surface && live->_buffer == backing) {
                if (bladeForWindow(desc)) live->_bladeDrawable = YES;
                return live;
            }
            if (!(desc.usage""",1))
# At a size larger than the panel CoreDisplay shrinks each picture (RunFullDisplayPipe) and makes its colour table anew for every one, as long as the
# device's widest 1D texture (16384, times three colours), on eight threads that wait for one lock: 3 to 5 cores. CoreDisplay alone is told 256.
# Its shader reads between the entries: exact for 8-bit pictures. When colours are also mixed (Night Shift) the darkest shades can be off by up to 6 of 255
# with a plain 2.2 profile, by less than one with an sRGB one.
PLUGIN+=(('static NSUInteger xcmDev_maxBufferLength(id self, SEL) {\n',"""static NSUInteger xcmDev_maxTextureWidth1D(id, SEL) {
    if (!xcmIsWindowServer()) return 16384;
    static std::atomic<void *> known{nullptr};
    void *const from = __builtin_return_address(0);
    if (known.load(std::memory_order_relaxed) == from) return 256;
    Dl_info in = {};
    const size_t size = dladdr(from, &in) && in.dli_fname ? strlen(in.dli_fname) : 0;
    if (size < 12 || strcmp(in.dli_fname + size - 12, "/CoreDisplay")) return 16384;
    known.store(from, std::memory_order_relaxed);
    os_log(OS_LOG_DEFAULT, "BladeMetal: CoreDisplay's colour table is 256 long");
    return 256;
}
static NSUInteger xcmDev_maxBufferLength(id self, SEL) {
""",1),
    ('            {"maxBufferLength", (IMP)xcmDev_maxBufferLength, "Q16@0:8"},\n',"""            {"maxBufferLength", (IMP)xcmDev_maxBufferLength, "Q16@0:8"},
            {"maxTextureWidth1D", (IMP)xcmDev_maxTextureWidth1D, "Q16@0:8"},
""",1))
# ImageIO turns a photo's HDR data into a picture on the graphics chip or, dot by dot, on the processor. It refuses the chip when the device's name holds
# "Intel" ("Intel GPU does not support argument buffers", HDRMetalContext init); ours does, at tier 2. A 50 megapixel photo from a phone took 15 s in
# Preview on all threads, 8 s on the chip, the same colours (2026-12-23). ImageIO alone gets the name without that word.
PLUGIN+=(('static NSString *xcmDev_name(id self, SEL) {\n',"""static NSString *xcmDev_nameTrue(id self);
// The owner's wish (2026-12-23): programs may be told another name for the chip. For show only: what it can do (supportsFamily and the rest) stays
// true, and WindowServer always gets the true name. Off unless set:   defaults write -g BladeChipName "Apple M3 Max"
// Programs that then go wrong get the true one:                       defaults write -g BladeTrueNameFor -array Blender
static NSString *bladeShownName(void) {
    static NSString *shown;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        if (xcmIsWindowServer()) return;
        auto global = [](CFStringRef key) { return CFBridgingRelease(CFPreferencesCopyValue(key, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost)); };
        id name = global(CFSTR("BladeChipName")), but = global(CFSTR("BladeTrueNameFor"));
        if (![name isKindOfClass:NSString.class] || ![name length] || [name length] > 60) return;
        if ([but isKindOfClass:NSArray.class] && [but containsObject:NSProcessInfo.processInfo.processName]) return;
        shown = [name copy];
    });
    return shown;
}
static NSString *xcmDev_name(id self, SEL) {
    if (NSString *shown = bladeShownName()) return shown;
    NSString *const name = xcmDev_nameTrue(self);
    void *const from = __builtin_return_address(0);
    static std::atomic<void *> known[4];            // the places in ImageIO that ask: there is one, twice
    for (auto &k : known) if (k.load(std::memory_order_relaxed) == from) return [name stringByReplacingOccurrencesOfString:@"Intel(R) " withString:@""];
    Dl_info in = {};
    const size_t size = dladdr(from, &in) && in.dli_fname ? strlen(in.dli_fname) : 0;
    if (size < 8 || strcmp(in.dli_fname + size - 8, "/ImageIO")) return name;
    for (auto &k : known) { void *none = nullptr; if (k.compare_exchange_strong(none, from) || none == from) break; }
    return [name stringByReplacingOccurrencesOfString:@"Intel(R) " withString:@""];
}
static NSString *xcmDev_nameTrue(id self) {
""",1),)
# Metal Performance Shaders (its graphs: Geekbench's machine learning, 2026-12-23) stitches through the older -newLibraryWithDAG:functions:error:, which
# was still Apple's own and sent our functions messages they do not know. The same work as for the public one, with the text of the graph as it comes.
PLUGIN+=(("""static id xcmDev_newLibraryWithStitched(id self, SEL, MTLStitchedLibraryDescriptor *d, NSError **error) {
    NSArray<MTLFunctionStitchingGraph *> *graphs = d.functionGraphs;
    NSArray<id<MTLFunction>> *functions = d.functions;
""","""static id bladeStitch(id self, NSString *dag, NSArray<id<MTLFunction>> *functions, NSError **error) NS_RETURNS_RETAINED;
static id xcmDev_newLibraryWithDAG(id self, SEL, NSString *dag, NSArray<id<MTLFunction>> *functions, NSError **error) NS_RETURNS_RETAINED;
static id xcmDev_newLibraryWithDAG(id self, SEL, NSString *dag, NSArray<id<MTLFunction>> *functions, NSError **error) {
    return bladeStitch(self, dag, functions, error);
}
static id xcmDev_newLibraryWithStitched(id self, SEL, MTLStitchedLibraryDescriptor *d, NSError **error) {
    NSArray<MTLFunctionStitchingGraph *> *graphs = d.functionGraphs;
    NSArray<id<MTLFunction>> *functions = d.functions;
""",1),
("""    NSString *dag = [(id<XcmOriginalStitching>)self newDagStringWithGraphs:graphs];
    if (!dag.length) {
""","""    return bladeStitch(self, [(id<XcmOriginalStitching>)self newDagStringWithGraphs:graphs], functions, error);
}
static id bladeStitch(id self, NSString *dag, NSArray<id<MTLFunction>> *functions, NSError **error) {
    if (!dag.length) {
""",1),
("""            {"newLibraryWithStitchedDescriptor:error:", (IMP)xcmDev_newLibraryWithStitched, "@32@0:8@16^@24"},
""","""            {"newLibraryWithStitchedDescriptor:error:", (IMP)xcmDev_newLibraryWithStitched, "@32@0:8@16^@24"},
            {"newLibraryWithStitchedDescriptorSPI:error:", (IMP)xcmDev_newLibraryWithStitched, "@32@0:8@16^@24"},
            {"newLibraryWithDAG:functions:error:", (IMP)xcmDev_newLibraryWithDAG, "@40@0:8@16@24^@32"},
""",1))
# A function made with constants, or under another name, went to the stitcher as it stands in its library, before both: "module contains unresolved
# function constants". Apple's own library class, still beneath ours, writes the finished one (MTLCompiler does the work, no chip is asked).
PLUGIN+=(("""static NSData *xcmExtractFunctionBitcode(XcmFunction *fn) {
    if (!fn || !fn->_library || !fn->_library->_metallibData) return nil;
""","""static NSData *bladeFinishedBitcode(XcmFunction *fn) {
    XcmLibrary *const from = fn->_library;
    static char key;
    id<MTLLibrary> twin = nil;
    @synchronized (from) {
        twin = objc_getAssociatedObject(from, &key);
        if (!twin) {
            Class base = objc_getClass("_MTLDevice");
            const SEL make = @selector(newLibraryWithData:error:);
            if (!base || ![base instancesRespondToSelector:make]) return nil;
            NSData *data = from->_metallibData;
            dispatch_data_t held = dispatch_data_create(data.bytes, data.length, nullptr, ^{ (void)data; });
            typedef id (*Make)(id, SEL, id, NSError **) NS_RETURNS_RETAINED;
            Make own = (Make)class_getMethodImplementation(base, make);
            twin = own(from->_device, make, held, nil);
            if (!twin) return nil;
            objc_setAssociatedObject(from, &key, twin, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
    }
    MTLFunctionDescriptor *d = [MTLFunctionDescriptor functionDescriptor];
    d.name = fn->_sourceName ?: fn->_name;
    if (fn->_sourceName && ![fn->_sourceName isEqualToString:fn->_name]) d.specializedName = fn->_name;
    d.constantValues = fn->_constantValues;
    NSError *why = nil;
    id finished = [twin newFunctionWithDescriptor:d error:&why];
    const SEL bytes = sel_registerName("bitcodeData");
    NSData *code = [finished respondsToSelector:bytes] ? ((id (*)(id, SEL))objc_msgSend)(finished, bytes) : nil;
    if (!code.length) os_log_error(OS_LOG_DEFAULT, "BladeMetal: %{public}@ was not finished for joining: %{public}@", fn->_name, why.localizedDescription ?: @"no code");
    return code.length ? code : nil;
}
static NSData *xcmExtractFunctionBitcode(XcmFunction *fn) {
    if (!fn || !fn->_library || !fn->_library->_metallibData) return nil;
    if (fn->_constantValues || (fn->_sourceName && ![fn->_sourceName isEqualToString:fn->_name]))
        if (NSData *finished = bladeFinishedBitcode(fn)) return finished;
""",1),)
# What programs of before Metal 4 call and the hosted driver left empty (metal/classic_metal.h): mesh, tile and indirect draws, dynamic libraries, and the steps
# opened with a descriptor, which were nil: their work was never done.
# Photos in Preview without HDR on this screen, which has none (metal/photo_sdr.h)
PLUGIN+=(('#include "XcmMetal4.inc.mm"\n','#include "XcmMetal4.inc.mm"\n#include "photo_sdr.h"\n__attribute__((constructor)) static void bladePhotosStart(void) { (void)bladePhotosForThisScreen(); }\n#include "about_label.h"\n__attribute__((constructor)) static void bladeAboutBegin(void) { bladeAboutStart(); }\n',1),)
# OpenGL programs whose 3D view has no size yet (Bambu Studio) are not ended any more (metal/gl_empty.h)
PLUGIN+=(('#include "XcmMetal4.inc.mm"\n','#include "XcmMetal4.inc.mm"\n#include "gl_empty.h"\n__attribute__((constructor)) static void bladeGLBegin(void) { bladeGLStart(); }\n',1),
    # A queue asked for with a description was nil: Apple's OpenGL over Metal asks so
    ('static id xcmDev_newCommandQueue(id self, SEL) {\n',"""static id xcmDev_newCommandQueueDescribed(id self, SEL, id description) NS_RETURNS_RETAINED;
static id xcmDev_newCommandQueueDescribed(id self, SEL, id description) {
    const NSUInteger most = [description respondsToSelector:@selector(maxCommandBufferCount)] ? ((NSUInteger (*)(id, SEL))objc_msgSend)(description, @selector(maxCommandBufferCount)) : 0;
    return xcmDev_newCommandQueueMax(self, nullptr, most ? most : 64);
}
static id xcmDev_newCommandQueue(id self, SEL) {
""",1),
    ('            {"newCommandQueue", (IMP)xcmDev_newCommandQueue, "@16@0:8"},\n','            {"newCommandQueue", (IMP)xcmDev_newCommandQueue, "@16@0:8"},\n            {"newCommandQueueWithDescriptor:", (IMP)xcmDev_newCommandQueueDescribed, "@24@0:8@16"},\n',1))
PLUGIN+=(('#include "XcmMetal4.inc.mm"\n','#include "XcmMetal4.inc.mm"\n#include "classic_metal.h"\n',1),
    ("""            {"newRenderPipelineStateWithTileDescriptor:error:", (IMP)xcmDev_newTilePSO, "@32@0:8@16^@24"},
""","""            {"newRenderPipelineStateWithTileDescriptor:error:", (IMP)bladeTilePipelineShort, "@32@0:8@16^@24"},
            {"newRenderPipelineStateWithTileDescriptor:options:reflection:error:", (IMP)bladeTilePipeline, "@48@0:8@16Q24^@32^@40"},
            {"newRenderPipelineStateWithTileDescriptor:options:completionHandler:", (IMP)bladeTilePipelineLater, "v40@0:8@16Q24@?32"},
            {"newRenderPipelineStateWithMeshDescriptor:options:reflection:error:", (IMP)bladeMeshPipeline, "@48@0:8@16Q24^@32^@40"},
            {"newRenderPipelineStateWithMeshDescriptor:options:completionHandler:", (IMP)bladeMeshPipelineLater, "v40@0:8@16Q24@?32"},
""",1),
    ('    id pso = xcmDev_newTilePSO(self, nullptr, desc, &err);\n','    id pso = bladeTilePipelineShort(self, nullptr, desc, &err);\n',1),
    ("""    Xm2vRenderPipelineDesc rd = {};
    rd.vertex_function = ((XcmFunction *)desc.vertexFunction)->_handle;
""","""    BOOL ex = NO;
    id made = bladeRenderPipelineEx(self, desc, error, &ex);
    if (ex) return made;
    Xm2vRenderPipelineDesc rd = {};
    rd.vertex_function = ((XcmFunction *)desc.vertexFunction)->_handle;
""",1),
    ("""    Xm2vComputePipeline *pso = (pubLinked.empty() && privLinked.empty())
""","""    const BOOL ex = desc.supportIndirectCommandBuffers || desc.preloadedLibraries.count;
    Xm2vComputePipeline *pso = ex ? bladeComputeEx(self, desc, pubLinked, privLinked) : (pubLinked.empty() && privLinked.empty())
""",1),
    ("""        if (error) *error = xcmError(MTLLibraryErrorDomain, MTLLibraryErrorCompileFailure, "Compute PSO failed");
        return nil;
    }
    return [[XcmComputePipeline alloc] initWithHandle:pso device:self];
}
static void xcmDev_newComputePSOAsync(""","""        if (error) *error = xcmError(MTLLibraryErrorDomain, MTLLibraryErrorCompileFailure, "Compute PSO failed");
        return nil;
    }
    XcmComputePipeline *made = [[XcmComputePipeline alloc] initWithHandle:pso device:self];
    if (desc.supportIndirectCommandBuffers) objc_setAssociatedObject(made, &kBladeIcb, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return made;
}
static void xcmDev_newComputePSOAsync(""",1),
    ("""_compute_pipeline_static_tg_mem(_handle) : 0; }
- (BOOL)supportIndirectCommandBuffers { return NO; }""","""_compute_pipeline_static_tg_mem(_handle) : 0; }
- (BOOL)supportIndirectCommandBuffers { return objc_getAssociatedObject(self, &kBladeIcb) != nil; }""",1),
    ('@interface XcmComputePipeline : XcmObject {','static char kBladeIcb;\n@interface XcmComputePipeline : XcmObject {',1))
# Memory of a program's own given to Metal without a deallocator was copied to the chip at every commit, whole, and what the chip wrote never came back: the
# answer was lost. The chip takes the pages themselves, as Metal promises. Not in WindowServer: CoreAnimation there may unmap them while they are in use.
PLUGIN+=(("""    Xm2vBuffer *b = (sForceNoCopyFallback || !deallocator) ? nullptr :
        xm2v_buffer_new_no_copy_dealloc(""","""    static const bool bladeOwn = !xcmIsWindowServer();
    const bool bladePages = bladeOwn && !(((uintptr_t)pointer | length) & (vm_page_size - 1)) && xcmRangeIsFullyWritable(pointer, length);
    Xm2vBuffer *b = (sForceNoCopyFallback || (!deallocator && !bladePages)) ? nullptr : !deallocator ? xm2v_buffer_new_no_copy(xd, pointer, length, opts) :
        xm2v_buffer_new_no_copy_dealloc(""",1),)
# The NVIDIA chip for the programs the owner lists (metal/nvidia_choice.h): NVK in the place of Intel's Vulkan. Should it not open, Intel's as always.
PLUGIN+=(("""/* ======================== Bundle Principal Class ======================== */
""","""#include "nvidia_choice.h"
#include "nvidia_start.h"
@interface XnuCpuMetalDevice : IOGPUMetalDevice
- (id)initWithAcceleratorPort:(unsigned)port;
- (id)initWithAcceleratorPort:(unsigned)port options:(unsigned long long)options;
@end
static bool bladeWantsNvidia(const std::string &library) {
    if (issetugid() || xcmIsWindowServer()) return false;
    id apps = CFBridgingRelease(CFPreferencesCopyValue(CFSTR("BladeNvidiaApps"), kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
    if (![apps isKindOfClass:NSArray.class]) apps = @[];
    char path[4096];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size)) return false;
    bool listed = getenv("BLADE_NVIDIA") != nullptr;     // for tests: 1, or "plain" for our own driver on that chip
    for (id app in (NSArray *)apps) listed |= [app isKindOfClass:NSString.class] && blade_of_application(path, [app UTF8String]);
    if (!listed) return false;
    const bool there = !access(library.c_str(), R_OK), up = there && blade_start_nvidia();
    os_log(OS_LOG_DEFAULT, "BladeMetal: %{public}s is listed for the NVIDIA chip: %{public}s", getprogname(),
           !up ? "the chip is not running, Intel's is taken" : !there ? "its library is missing, Intel's is taken" : "yes");
    return up && there;
}
// The whole of Metal on that chip is NullMoth's driver (GPL 3, github.com/nullmoth/nvidia-macos-driver), a bundle of its own beside this one. Not there, or it
// does not open: nil, and this driver draws with the chip as before.
static id bladeOpenNullMoth(const std::string &contents, unsigned port) {
    const char *test = getenv("BLADE_NVIDIA");
    if (test && !strcmp(test, "plain")) return nil;
    const size_t bundle = contents.rfind("/BladeMetal.bundle/");
    if (bundle == std::string::npos) return nil;
    const std::string file = contents.substr(0, bundle) + "/NVMTL.bundle/Contents/MacOS/NVMTL";
    if (access(file.c_str(), R_OK)) return nil;
    if (!dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL)) {
        os_log_error(OS_LOG_DEFAULT, "BladeMetal: NullMoth's driver was not loaded: %{public}s", dlerror() ?: "?");
        return nil;
    }
    Class device = objc_getClass("NVMTLDevice");
    id made = device ? [(XnuCpuMetalDevice *)[device alloc] initWithAcceleratorPort:port] : nil;
    os_log(OS_LOG_DEFAULT, "BladeMetal: %{public}s has NullMoth's driver: %{public}s", getprogname(), made ? "yes" : "no, it did not open");
    return made;
}

/* ======================== Bundle Principal Class ======================== */
""",1),
("""        directDylib = useVenus ? venusDylib : lvpDylib;
        icdJson = useVenus ? venusIcd : lvpIcd;
    }
""","""        directDylib = useVenus ? venusDylib : lvpDylib;
        icdJson = useVenus ? venusIcd : lvpIcd;
    }
    const std::string nvidia = contentsDir.empty() ? "" : contentsDir + "/Frameworks/libvulkan_nouveau.dylib";
    const bool wantsNvidia = !customDriver && !forcedBackend && useVenus && bladeWantsNvidia(nvidia);
""",1),
("""    void *driverHandle = nullptr;
    void *directPfn = directDylib.empty()""","""    void *driverHandle = nullptr;
    if (wantsNvidia) {
        if (id full = bladeOpenNullMoth(contentsDir, port)) { gDevicesByRegID[rid] = full; return full; }
        const std::string cache = cacheDir[0] ? std::string(cacheDir) + "/nvidia" : "";
        if (!cache.empty()) mkdir(cache.c_str(), 0700);
        void *own = nullptr, *entry = xcmLoadDirectDriver(nvidia, &own);
        id chosen = entry ? xcmOpenSyncWithLock(box, loader.c_str(), entry, own, "", cache.c_str(), port) : nil;
        if (chosen) return chosen;
        os_log_error(OS_LOG_DEFAULT, "BladeMetal: the NVIDIA chip did not open for %{public}s, Intel's is taken", getprogname());
    }
    void *directPfn = directDylib.empty()""",1),
("""/* ======================== Bundle Principal Class ======================== */

@interface XnuCpuMetalDevice : IOGPUMetalDevice
- (id)initWithAcceleratorPort:(unsigned)port;
- (id)initWithAcceleratorPort:(unsigned)port options:(unsigned long long)options;
@end
""","""/* ======================== Bundle Principal Class ======================== */
""",1))
# What a pipeline's shaders take, for the programs that ask (metal/pipeline_facts.h)
PLUGIN+=(("""static id xcmDev_newRenderPSOOpts(id self, SEL, MTLRenderPipelineDescriptor *desc, MTLPipelineOption, MTLRenderPipelineReflection **refl, NSError **error) {
    if (refl) *refl = nil;
    return xcmDev_newRenderPSO(self, nullptr, desc, error);
""","""static id xcmDev_newRenderPSOOpts(id self, SEL, MTLRenderPipelineDescriptor *desc, MTLPipelineOption, MTLRenderPipelineReflection **refl, NSError **error) {
    if (refl) *refl = nil;
    id made = xcmDev_newRenderPSO(self, nullptr, desc, error);
    if (made && refl) *refl = bladeRenderFacts(bladeCode(desc.vertexFunction), desc.vertexFunction.name, bladeCode(desc.fragmentFunction), desc.fragmentFunction.name, desc.vertexDescriptor);
    return made;
""",1),
("""static id xcmDev_newComputePSOOpts(id self, SEL, id<MTLFunction> fn, MTLPipelineOption, MTLComputePipelineReflection **refl, NSError **error) {
    if (refl) *refl = nil;
    return xcmDev_newComputePSO(self, nullptr, fn, error);
""","""#include "pipeline_facts.h"
static NSData *bladeCode(id<MTLFunction> fn) { return [(id)fn isKindOfClass:[XcmFunction class]] ? xcmExtractFunctionBitcode((XcmFunction *)fn) : nil; }
static id xcmDev_newComputePSOOpts(id self, SEL, id<MTLFunction> fn, MTLPipelineOption, MTLComputePipelineReflection **refl, NSError **error) {
    if (refl) *refl = nil;
    id made = xcmDev_newComputePSO(self, nullptr, fn, error);
    if (made && refl) *refl = bladeComputeFacts(bladeCode(fn), fn.name);
    return made;
""",1),
("""        id pso = xcmDev_newComputePSO(self, nullptr, fn, &err);
        if (handler) handler(pso, nil, err);
""","""        MTLComputePipelineReflection *refl = nil;
        id pso = xcmDev_newComputePSOOpts(self, nullptr, fn, 0, &refl, &err);
        if (handler) handler(pso, refl, err);
""",1),
("""    if (desc.supportIndirectCommandBuffers) objc_setAssociatedObject(made, &kBladeIcb, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
""","""    if (desc.supportIndirectCommandBuffers) objc_setAssociatedObject(made, &kBladeIcb, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (refl) *refl = bladeComputeFacts(xcmExtractFunctionBitcode((XcmFunction *)desc.computeFunction), desc.computeFunction.name);
""",1))
KEXTS=HOSTED/'x86/kexts'
# The hosted accelerator, its display pipe and its screen, for a screen in the graphics chip's own memory: mapped
# write-combined, exactly as large as it is (no second picture and no header of Linux's behind it), at 60 Hz for now.
ACCELERATOR=(('XnuCpuMetalAccelerator','BladeMetalAccelerator',18),
    ('"XnuCpuMetal"','"BladeMetal"',1),
    ('"XnuCpuMetal (lavapipe)"','"Intel UHD Graphics"',1),
    ('kDefaultRefreshHz = 144','kDefaultRefreshHz = 240',1),
    ('const IOByteCount totalBytes = 2ULL * slot + 4096ULL;','const IOByteCount totalBytes = fbBytes;',1),
    ('kIOMapAnywhere | kIOMapCopybackInnerCache','kIOMapAnywhere | kIOMapWriteCombineCache',2),
    ("""				volatile XnuFbHdr *hdr = (volatile XnuFbHdr *)(fScanout + 2ULL * slot);
				if (hdr->magic == kXnuFbMagic && hdr->version == 1 && hdr->slotStride == slot) {
					fFbHdr = hdr;
					fFbSlotStride = slot;
				}
""",'',1),
    ('		const IOByteCount slot = (fbBytes + 4095ULL) & ~4095ULL;\n','',1),
    ('#include <string.h>\n','#include <string.h>\n#include "blade_log.h"\n\nvoid (*bladeSay)(const char *, ...);\n',1),
    ('	const char *pname = provider ? provider->getName() : nullptr;\n',"""	const char *pname = provider ? provider->getName() : nullptr;
	if (OSData *say = OSDynamicCast(OSData, provider->getProperty("BladeSay"))) {
		if (say->getLength() == sizeof(bladeSay)) memcpy(&bladeSay, say->getBytesNoCopy(), sizeof(bladeSay));
		provider->removeProperty("BladeSay");
	}
	if (OSData *flip = provider ? OSDynamicCast(OSData, provider->getProperty("BladeFlip")) : nullptr) {
		if (flip->getLength() == sizeof(bladeFlip)) memcpy(&bladeFlip, flip->getBytesNoCopy(), sizeof(bladeFlip));
		provider->removeProperty("BladeFlip");
	}
""",1))
# Linearization is for plane 0 (+4, which was missing: IOPresentment dropped the entry, CoreDisplay saw no linearization at
# all) and can change between two pictures (flag 4), as the matrix and the gamma table already say. Without both
# CoreDisplay colours one picture with the GPU instead, and that state then keeps itself: each picture got an extra pass
# over the whole screen, a table made anew under a lock, and a wait. blade-color=0: as before. The tables that now come
# here instead are NOT applied yet, only logged (raw float bits): the pipe's own colour hardware is the next step.
ACCELERATOR+=(('				put32(0x000, 0x00100000); put32(0x00c, 0x41855555);\n',"""				uint32_t colour = 1;
				PE_parse_boot_argn("blade-color", &colour, sizeof(colour));
				put32(0x000, colour ? 0x00100004 : 0x00100000); put32(0x00c, 0x41855555);
				if (colour) put32(0x004, 1); // for plane 0: without it IOPresentment drops the whole entry
""",1),
    ('	case 11: // transaction_set_pipe_postcscgamma_vid\n		ret = kIOReturnSuccess;\n',"""	case 11: // transaction_set_pipe_postcscgamma_vid
		bladeTable(selector, args);
		ret = kIOReturnSuccess;
""",1),
    ('IOReturn XnuDisplayPipeUserClient::doTransactionEnd(',"""// What the display hardware is asked to do to the colours: each different table once.
static void bladeColour(const char *what, uint32_t selector, const uint32_t *words, uint32_t count, uint64_t size)
{
	static uint32_t seen[24];
	static uint32_t known;
	uint32_t sum = 2166136261u ^ selector;
	for (uint32_t i = 0; i < count; i++) sum = (sum ^ words[i]) * 16777619u;
	for (uint32_t i = 0; i < known; i++) if (seen[i] == sum) return;
	if (known == 24) return;
	seen[known++] = sum;
	IOLog("blade-color: %s %u, %llu bytes\\n", what, selector, (unsigned long long)size);
	for (uint32_t i = 0; i + 8 <= count; i += 8)
		IOLog("blade-color:  %08x %08x %08x %08x %08x %08x %08x %08x\\n", words[i], words[i + 1], words[i + 2], words[i + 3],
		    words[i + 4], words[i + 5], words[i + 6], words[i + 7]);
}

static void bladeTable(uint32_t selector, IOExternalMethodArguments *args)
{
	uint32_t words[16 + 4 * 16] = {};       // the head, then 16 places spread over the rest
	const uint64_t size = args->structureInputDescriptor ? args->structureInputDescriptor->getLength() : args->structureInputSize;
	IOMemoryDescriptor *from = args->structureInputDescriptor;
	if (size < 64 || size > 0x300000 || (!from && !args->structureInput)) return;
	if (from && from->prepare(kIODirectionOut) != kIOReturnSuccess) return;
	for (uint32_t i = 0; i < 17; i++) {
		const uint64_t at = i == 0 ? 0 : (64 + (size - 64 - 16) * (i - 1) / 15) & ~3ULL;
		const uint32_t bytes = i == 0 ? 64 : 16;
		uint32_t *const to = i == 0 ? words : words + 16 + 4 * (i - 1);
		if (at + bytes > size) continue;
		if (from) from->readBytes(at, to, bytes);
		else memcpy(to, (const uint8_t *)args->structureInput + at, bytes);
	}
	if (from) from->complete(kIODirectionOut);
	words[0] = 0;                           // the transaction's number
	bladeColour("table", selector, words, sizeof(words) / 4, size);
}

IOReturn XnuDisplayPipeUserClient::doTransactionEnd(""",1),
    ('	if ((dirtyMask & 1ULL) && planeType == 1 && surfaceID != 0) {\n',"""	if (dirtyMask & 0x40ULL) {              // the colour matrix
		uint32_t matrix[24] = {};
		memcpy(matrix, in + 0xb0, 0x48);
		bladeColour("matrix", 64, matrix, 24, 0x48);
	}
	if ((dirtyMask & 1ULL) && planeType == 1 && surfaceID != 0) {
""",1))
# Pictures are drawn out of sight (rootprobe/flip.inc), and the log says how long WindowServer itself takes for one.
ACCELERATOR+=(("""		if (guessed && fAccel && fAccel->fSwapper) {
			IOLockUnlock(fLock);
			return kIOReturnSuccess;""","""		if (guessed && fAccel && fAccel->fSwapper) {
			IOLockUnlock(fLock);
			return kIOReturnNotReady;       // thrown away: BladeMetal.bundle need not prepare the next ones""",1),)
ACCELERATOR+=(('void (*bladeSay)(const char *, ...);\n','void (*bladeSay)(const char *, ...);\nextern volatile bool bladePanelTurned;       // BladePanel.cpp\nstatic struct { uint8_t *(*next)(void); void (*show)(void); void (*shown)(void); bool (*take)(void *, uint64_t, uint32_t, uint32_t, uint64_t); bool (*settled)(void); uint64_t (*early)(void); uint32_t (*dark)(void); } bladeFlip;\n#include "dark_pace.h"\n',1),
    ('	uint8_t *dstBase = fFbHdr ? (fScanout + (size_t)nextSlot * fFbSlotStride) : fScanout;\n',"""	bool direct = false;
	if (bladeFlip.take && !bladePanelTurned && format == kFormatBGRA && width == fVideo.v_width && height == fVideo.v_height && base + height * rowBytes <= memory->getLength()) {
		outsideWatchLive(fLastSurface);
		if (fDirectWrong < 8) {
			// The screen reads memory, not the processor's cache. The first one only after it was taken: while this is off, nothing is emptied.
			if (fDirectLast) bladeForget(srcBase + base, rowBytes * height);
			direct = bladeFlip.take(memory, base, (uint32_t)width, (uint32_t)height, rowBytes);
			if (direct && !fDirectLast) bladeForget(srcBase + base, rowBytes * height);
		}
	}
	fDirectLast = direct ? fLastSurface : 0;
	fLatch = direct;
	uint8_t *const hidden = !direct && bladeFlip.next && fVideo.v_rowBytes == fVideo.v_width * 4 ? bladeFlip.next() : nullptr;   // the kernel checked the chip's screen is this one
	uint8_t *dstBase = hidden ? hidden : fScanout;
""",1),
    ('	if (fFbHdr) {\n		__atomic_store_n(&fFbHdr->activeW',"""	if (hidden) bladeFlip.show();
	if (bladeFlip.shown) bladeFlip.shown();
	if (fFbHdr) {
		__atomic_store_n(&fFbHdr->activeW""",1),
    ('	uint32_t fNotDrawn = 0;\n','	uint32_t fNotDrawn = 0;\n	uint64_t fToldAt = 0, fMakingNs = 0, fMakingMaxNs = 0;       // from "the last one is shown" to the next picture\n	uint32_t fMade = 0;\n',1),
    ('	fShownCount -= n;\n','	if (n) fToldAt = now;\n	fShownCount -= n;\n',1),
    ('		fSwaps[fSwapCount++] = { surfaceID, fCurrentTxID, txBlock };\n',"""		fSwaps[fSwapCount++] = { surfaceID, fCurrentTxID, txBlock, mach_absolute_time() };
		if (surfaceID && fToldAt) {
			uint64_t making = 0;
			absolutetime_to_nanoseconds(mach_absolute_time() - fToldAt, &making);
			fToldAt = 0;
			if (making < 250000000ULL) {
				fMade++;
				fMakingNs += making;
				if (making > fMakingMaxNs) fMakingMaxNs = making;
			}
		}
""",1),
    ('	struct Swap { uint32_t surface; uint32_t id; uint64_t block; };\n',
     '	struct Swap { uint32_t surface; uint32_t id; uint64_t block; uint64_t at; };\n',1),
    ('	void armVBLTimer();\n','	void armVBLTimer(bool quick = false);\n',1),
    ('	bool fTimerArmed = false;\n','	bool fTimerArmed = false, fFastComplete = true;\n',1),
    ('	fRefreshHz = hz;\n',"""	fRefreshHz = hz;
	uint32_t fastComplete = 1;
	PE_parse_boot_argn("blade-fast-complete", &fastComplete, sizeof(fastComplete));
	fFastComplete = (fastComplete != 0);
""",1),
    ("""void XnuDisplayPipeUserClient::armVBLTimer()
{
	if (!fVBLTimer || !fVBLPeriodNs) return;
	AbsoluteTime now = 0;
	clock_get_uptime(&now);
	uint64_t nowNs = 0;
	absolutetime_to_nanoseconds(now, &nowNs);
	uint64_t rem = fVBLPeriodNs - (nowNs % fVBLPeriodNs);
	if (rem < 500000ULL) rem += fVBLPeriodNs;
""",
     """void XnuDisplayPipeUserClient::armVBLTimer(bool quick)
{
	if (!fVBLTimer || !fVBLPeriodNs) return;
	AbsoluteTime now = 0;
	clock_get_uptime(&now);
	uint64_t nowNs = 0;
	absolutetime_to_nanoseconds(now, &nowNs);
	uint64_t rem = quick ? 1000000ULL : (fVBLPeriodNs - (nowNs % fVBLPeriodNs));
	if (!quick && rem < 500000ULL) rem += fVBLPeriodNs;
""",1),
    ("""		if (swap.block) {
			if (self->fShownCount == kMaxShown) self->completeShown(1);
			self->fShown[self->fShownCount++] = { swap.block, swap.id };
		}
	}
	const bool needArm = !self->fClosed && !self->fTimerArmed && (self->fShownCount > 0 || self->fVBLArmed);
	if (needArm) self->fTimerArmed = true;
	IOLockUnlock(self->fLock);
	if (needArm) self->armVBLTimer();
""",
     """		if (swap.block) {
			if (self->fShownCount == kMaxShown) self->completeShown(1);
			self->fShown[self->fShownCount++] = { swap.block, swap.id };
			if (self->fFastComplete && swap.surface) {
				uint64_t elapsed = 0;
				absolutetime_to_nanoseconds(mach_absolute_time() - swap.at, &elapsed);
				if (elapsed >= 500000ULL) self->completeShown(self->fShownCount);
			}
		}
	}
	const bool needArm = !self->fClosed && !self->fTimerArmed && (self->fShownCount > 0 || self->fVBLArmed);
	const bool quick = self->fFastComplete && self->fShownCount > 0 && !self->fVBLArmed;
	if (needArm) self->fTimerArmed = true;
	IOLockUnlock(self->fLock);
	if (needArm) self->armVBLTimer(quick);
""",1),
    ('	uint32_t fLastFormat = 0;\n',
     '	uint32_t fLastFormat = 0;\n	uint64_t fLastW = 0, fLastH = 0;\n',1),
    ('	if (format != fLastFormat || fFrames < 3) {\n',
     '	if (format != fLastFormat || width != fLastW || height != fLastH || fFrames < 3) {\n		fLastW = width; fLastH = height;\n',1),
    ("""	if (format == kFormatBGRA) {
		if (rowBytes == fVideo.v_rowBytes && copyW == fVideo.v_width) {
			memcpy(dstBase, srcBase + base, copyH * rowBytes);
		} else {
			size_t lineBytes = (size_t)copyW * 4;
			for (uint64_t y = 0; y < copyH; y++) {
				memcpy(dstBase + y * fVideo.v_rowBytes, srcBase + base + y * rowBytes, lineBytes);
			}
		}
	}""",
     """	if (direct) {
	} else if (format == kFormatBGRA) {
		if (width != fVideo.v_width || height != fVideo.v_height) {
			if (base + height * rowBytes <= memory->getLength()) {
				const uint64_t dw = fVideo.v_width, dh = fVideo.v_height;
				const uint64_t stepX = (width << 16) / dw;
				for (uint64_t y = 0; y < dh; y++) {
					const uint64_t sy = y * height / dh;
					const uint32_t *srow = (const uint32_t *)(srcBase + base + sy * rowBytes);
					uint32_t *drow = (uint32_t *)(dstBase + y * fVideo.v_rowBytes);
					uint64_t fx = 0;
					for (uint64_t x = 0; x < dw; x++, fx += stepX) {
						drow[x] = srow[fx >> 16];
					}
				}
			}
		} else if (rowBytes == fVideo.v_rowBytes && copyW == fVideo.v_width) {
			memcpy(dstBase, srcBase + base, copyH * rowBytes);
		} else {
			size_t lineBytes = (size_t)copyW * 4;
			for (uint64_t y = 0; y < copyH; y++) {
				memcpy(dstBase + y * fVideo.v_rowBytes, srcBase + base + y * rowBytes, lineBytes);
			}
		}
	}""",1),
    ('		fSameAgain = 0;\n',"""		IOLog("xnudisplaypipe: from one shown to the next handed in: %u times, avg %llu us, max %llu us\\n", fMade,
		    (unsigned long long)(fMade ? fMakingNs / fMade / 1000ULL : 0), (unsigned long long)(fMakingMaxNs / 1000ULL));
		fMade = 0;
		fMakingNs = fMakingMaxNs = 0;
		fSameAgain = 0;
""",1))
# How many pictures really reached the laptop's screen since the start, the time spent waiting for the chip and copying (microseconds); for everybody
# to read: ioreg, tools/turn_time.m. Every 4th picture.
ACCELERATOR+=(('	fCopyNsTotal += ns;\n',"""	fCopyNsTotal += ns;
	if (!fOutside && fAccel && fFrames % 4 == 0) {
		const uint64_t numbers[6] = { fFrames, fWaitedAllNs / 1000ULL, fCopyNsTotal / 1000ULL, fVBLCount, fNotDrawn, fOverdrawn };
		fAccel->setProperty("BladePictures", (void *)numbers, sizeof(numbers));
	}
""",1),
    ('	fPendingNs += waited;\n','	fPendingNs += waited;\n	fWaitedAllNs += waited;\n',1),
    ('	uint64_t fPendingNs = 0, fPendingMaxNs = 0;','	uint64_t fWaitedAllNs = 0, fPendingNs = 0, fPendingMaxNs = 0;',1))
# With a desktop larger than the panel no frame counts as "the display waits for it" (bladeLargerDesktop), so nothing was marked as
# still being drawn, and the kernel (waitDrawn) copied at once whatever WindowServer handed in: black dashes at the top of a picture
# that then stayed (owner's video, 2026-12-21). Now all it draws of the panel's size or more is marked from commit until it is written.
PLUGIN+=(('    BOOL _displayOnly;   // every surface it draws','    NSArray<XcmTexture *> *_bladeMarked;    // marked as still being drawn, although the frame is waited for here too\n    BOOL _displayOnly;   // every surface it draws',1),
    ("""            for (XcmTexture *tex in _dirtyIOSurfaceTextures) [tex displayWritePending];
        }
""","""            for (XcmTexture *tex in _dirtyIOSurfaceTextures) [tex displayWritePending];
        } else if (nDirty && _handle && bladeLargerDesktop()) {
            const uint32_t panel = bladePanelSize();
            NSMutableArray<XcmTexture *> *marked = [NSMutableArray array];
            for (XcmTexture *tex in _dirtyIOSurfaceTextures) {
                if (tex->_iosurface && IOSurfaceGetWidth(tex->_iosurface) >= panel >> 16 && IOSurfaceGetHeight(tex->_iosurface) >= (panel & 0xffff)) [marked addObject:tex];
            }
            for (XcmTexture *tex in marked) [tex displayWritePending];
            _bladeMarked = marked;
        }
""",1),
    ("""        [_dirtyIOSurfaceTextures removeAllObjects];
    }
    [self _endSurfaceUses];""","""        [_dirtyIOSurfaceTextures removeAllObjects];
        for (XcmTexture *tex in _bladeMarked) [tex displayWriteDone];
        _bladeMarked = nil;
    }
    [self _endSurfaceUses];""",1))
# The display chip reads memory, not the processor's caches (metal/kext/blade_copy.h).
ACCELERATOR+=(('void XnuDisplayPipeUserClient::copySurface(IOSurface *surface)\n','#include "blade_copy.h"\nvoid XnuDisplayPipeUserClient::copySurface(IOSurface *surface)\n',1),
    ('''		} else if (rowBytes == fVideo.v_rowBytes && copyW == fVideo.v_width) {
			memcpy(dstBase, srcBase + base, copyH * rowBytes);
		} else {
			size_t lineBytes = (size_t)copyW * 4;
			for (uint64_t y = 0; y < copyH; y++) {
				memcpy(dstBase + y * fVideo.v_rowBytes, srcBase + base + y * rowBytes, lineBytes);
			}
		}
''','''		} else {
			static uint32_t useless, seen, checked;
			const size_t lineBytes = (size_t)copyW * 4;
			const BladePicture p = bladePictureCopy(dstBase, fVideo.v_rowBytes, srcBase + base, rowBytes, lineBytes, copyH, [](unsigned ms) { IOSleep(ms); }, &useless);
			if (!(++checked & 4095)) IOLog("blade-picture: %u pictures checked, %u had blank lines\\n", checked, seen);
			if (p.tried && (++seen <= 20 || !(seen & (seen - 1))))
				IOLog("blade-picture: %u: %u blank lines, rows %u to %u; with the cache emptied %u; 4 ms later %u\\n", seen, (uint32_t)p.found.lines,
				    (uint32_t)(p.found.first / lineBytes), (uint32_t)(p.found.last / lineBytes), (uint32_t)p.emptied, (uint32_t)p.later);
		}
''',1),
    ('memcpy(dst, fLineBuf, (size_t)copyW * 4);','bladeScreenCopy(dst, fLineBuf, (size_t)copyW * 4);',1))
PANEL=(('XnuCpuMetalAccelerator','BladeMetalAccelerator',4),
    ('kDefaultRefreshHz = 144','kDefaultRefreshHz = 240',1),
    ('extern "C" long xnulinux_chan_control(int op, unsigned int channel);\n',
     '// No Linux here, so no channel to it: no backlight control yet, and the one size of the screen.\nstatic long xnulinux_chan_control(int, unsigned int) { return -2; }\n',1),
    ('extern "C" long xnulinux_chan_write(unsigned int channel, const void *bytes, unsigned long length);\n',
     'static long xnulinux_chan_write(unsigned int, const void *, unsigned long) { return -2; }\n',1),
    ('fromPath("/chosen/xnulinux-gpu", gIODTPlane)','fromPath("/chosen", gIODTPlane)',1),
    ('kFramebufferSupportsCopybackCache','0',1),
    ('#include <pexpert/pexpert.h>\n','#include <pexpert/pexpert.h>\n#include "blade_log.h"\n',1),
    ("""extern "C" {
kern_return_t native_kext_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
kern_return_t native_kext_stop(kmod_info_t *, void *) { return KERN_SUCCESS; }
}""",'',1))
# The pointer: the kernel's rootprobe/pointer.inc shows it on the chip's own plane; IOFramebuffer turns macOS's picture into pixels.
# The backlight: rootprobe/backlight.inc drives Intel Tiger Lake PWM or eDP DPCD AUX up to 100% hardware peak.
PANEL+=(('	SInt32 fValue = 768;\n	bool fSaid = false;\n	void publish();\n',
         '	SInt32 fValue = 768;\n	bool fSaid = false;\n	struct { void (*set)(uint32_t); uint32_t (*get)(void); } fBacklight = {};\n	void publish();\n',1),
    ("""	long err = xnulinux_chan_control(0, kChan);
	if (err) {
		IOLog("XnuDisplay: no channel to Linux's backlight (%ld)\\n", err);
		return false;
	}""",
     """	IOService *nub = provider ? provider->getProvider() : nullptr;
	OSData *calls = nub ? OSDynamicCast(OSData, nub->getProperty("BladeBacklight")) : nullptr;
	if (!calls || calls->getLength() != sizeof(fBacklight)) {
		IOLog("XnuDisplay: no native backlight driver\\n");
		return false;
	}
	memcpy(&fBacklight, calls->getBytesNoCopy(), sizeof(fBacklight));
	nub->removeProperty("BladeBacklight");
	if (fBacklight.get) {
		uint32_t cur = fBacklight.get();
		if (cur <= (uint32_t)kMax) fValue = (SInt32)cur;
	}""",1),
    ("""	long r = xnulinux_chan_write(kChan, &v, sizeof(v));
	if (r == sizeof(v) && !fSaid) {
		fSaid = true;
		IOLog("XnuDisplay: Linux sets the backlight\\n");
	}""",
     """	if (fBacklight.set) {
		fBacklight.set(v);
		if (!fSaid) {
			fSaid = true;
			IOLog("XnuDisplay: native backlight set to %u\\n", v);
		}
	}""",1),
    ('	IOReturn getTimingInfoForDisplayMode(IODisplayModeID displayMode, IOTimingInformation *info) override;\n',
     '	IOReturn getTimingInfoForDisplayMode(IODisplayModeID displayMode, IOTimingInformation *info) override;\n	IOReturn validateDetailedTiming(void *description, IOByteCount descripSize) override;\n	IOReturn setDetailedTimings(OSArray *array) override;\n',1),
    ('	IOWorkLoop *fVBLWorkLoop = nullptr;\n','	void flushCursor() override;\n	IOReturn setCursorImage(void *image) override;\n	IOReturn setCursorState(SInt32 x, SInt32 y, bool visible) override;\n	struct { bool (*picture)(const uint32_t *, uint32_t, uint32_t); void (*place)(int32_t, int32_t, bool); } fPointer = {};\n	uint32_t *fPointerPixels = nullptr, *fPointerTurned = nullptr;\n	uint32_t fPointerWide = 0, fPointerHigh = 0, fPointerTurn = 0;\n	bool showPointer();\n	uint32_t fPointerDrawn = 0, fPointerMoved = 0, fPointerPictures = 0, fPointerRefused = 0;\n	uint64_t fPointerTold = 0;\n	uint64_t (*fHwVBL)(uint64_t, bool) = nullptr;\n\tstatic constexpr IODisplayModeID kScaledBaseID = 200;\n	static constexpr uint32_t kMaxScaledModes = 32;\n	IODetailedTimingInformationV2 fScaled[kMaxScaledModes] {};\n	IODisplayModeID fScaledID[kMaxScaledModes] {};\n	uint32_t fScaledCount = 0, fScaledOwn = 0;\n	uint32_t fValidateLog = 0;\n	int32_t scaledIndex(IODisplayModeID mode) const { for (uint32_t i = 0; i < fScaledCount; i++) if (fScaledID[i] == mode) return (int32_t)i; return -1; }\n	IOWorkLoop *fVBLWorkLoop = nullptr;\n',1),
    ('	// Boot display marker; IOGraphics/AppleDisplay populates IOFBConfig and display properties itself.\n	setProperty("AAPL,boot-display", kOSBooleanTrue);\n',
     """	// Boot display marker; IOGraphics/AppleDisplay populates IOFBConfig and display properties itself.
	setProperty("AAPL,boot-display", kOSBooleanTrue);
	// The steps of macOS's gamma table, 256 when nothing is said. CoreDisplay works the table out anew for every picture, each step
	// on up to eight threads that wait for one lock (AddEOTF: most of WindowServer's processor time), and this pipe throws it away.
	uint32_t steps = 16;
	PE_parse_boot_argn("blade-gamma", &steps, sizeof(steps));
	if (steps >= 2 && steps <= 1024) setProperty(kIOFBGammaCountKey, (uint64_t)steps, 32);
	uint32_t hidpi = 1;
	PE_parse_boot_argn("blade-hidpi", &hidpi, sizeof(hidpi));
	if (hidpi) {
		IODisplayScalerInformation scaler = {};
		scaler.scalerFeatures = kIOScaleCanUpSamplePixels | kIOScaleCanDownSamplePixels;
		scaler.maxHorizontalPixels = 4096;
		scaler.maxVerticalPixels = 4096;
		setProperty(kIOFBScalerInfoKey, &scaler, sizeof(scaler));
		// The driver's own larger desktops ("More Space"): macOS installs none here, because it takes this screen for Apple's
		// own "717", whose file has no scaled sizes. BladeMetal in WindowServer fits the picture to the panel (bladeFit).
		static constexpr struct { uint32_t up, down; } kLarger[] = {{6, 5}, {5, 4}, {7, 5}};
		IOTimingInformation own = {};
		if (getTimingInfoForDisplayMode(kOwnModeID, &own) == kIOReturnSuccess) {
			for (const auto &by : kLarger) {
				IODetailedTimingInformationV2 t = own.detailedInfo.v2;
				t.horizontalScaled = (UInt32)(fVideo.v_width * by.up / by.down) & ~15u;
				t.verticalScaled = ((UInt32)((uint64_t)t.horizontalScaled * fVideo.v_height / fVideo.v_width) + 1) & ~1u;
				fScaled[fScaledCount] = t;
				fScaledID[fScaledCount] = kScaledBaseID + 100 + (IODisplayModeID)fScaledCount;
				fScaledCount++;
			}
		}
		fScaledOwn = fScaledCount;
		setProperty("BladePanelSize", (uint64_t)fVideo.v_width << 16 | fVideo.v_height, 32);
	}
""",1),
    # What WindowServer says of itself: 1 running; 2 to 4 changing over, and then CoreDisplay does all of its colour work for every picture.
    ("""	case 0x77736161u: // 'wsaa' (kIOWSAA)
		return kIOReturnSuccess;
""","""	case 0x77736161u: // 'wsaa' (kIOWSAA)
		{                                       // CoreDisplay sends it as 'wsrv'
			static uint32_t said;
			if (said < 40) {
				said++;
				IOLog("blade-wsaa: %x (%x)\\n", (unsigned)value, (unsigned)attribute);
			}
		}
		return kIOReturnSuccess;
""",1),
    ("""bool XnuAppleIntelFramebuffer::sizeOf(IODisplayModeID mode, uint32_t *w, uint32_t *h) const
{
	uint32_t tw = (uint32_t)fVideo.v_width, th = (uint32_t)fVideo.v_height;""",
     """bool XnuAppleIntelFramebuffer::sizeOf(IODisplayModeID mode, uint32_t *w, uint32_t *h) const
{
	int32_t si = scaledIndex(mode);
	if (si >= 0) {
		const IODetailedTimingInformationV2 &t = fScaled[si];
		*w = t.horizontalScaled ? t.horizontalScaled : t.horizontalActive;
		*h = t.verticalScaled ? t.verticalScaled : t.verticalActive;
		return *w != 0 && *h != 0;
	}
	uint32_t tw = (uint32_t)fVideo.v_width, th = (uint32_t)fVideo.v_height;""",1),
    ("""	if (fAccel)
		fAccel->callPlatformFunction("XnuDisplaySize", false, (void *)(uintptr_t)w, (void *)(uintptr_t)h, nullptr, nullptr);""",
     """	const bool isScaled = scaledIndex(fMode) >= 0 || turnedLarger(fMode) >= 0;
	if (turnOf(fMode) & 0x10) {     // everybody here goes by the panel's own shape
		const uint32_t side = w;
		w = h;
		h = side;
	}
	const uint32_t pw = isScaled ? (uint32_t)fVideo.v_width : w;
	const uint32_t ph = isScaled ? (uint32_t)fVideo.v_height : h;
	if (fAccel)
		fAccel->callPlatformFunction("XnuDisplaySize", false, (void *)(uintptr_t)pw, (void *)(uintptr_t)ph, nullptr, nullptr);
	setProperty("BladeScreenSize", (uint64_t)w << 16 | h, 32);""",1),
    ("""IODeviceMemory *XnuAppleIntelFramebuffer::getApertureRange(IOPixelAperture aperture)
{
	uint32_t w = 0, h = 0;
	if (aperture != kIOFBSystemAperture || !sizeOf(fMode, &w, &h)) return nullptr;
	return IODeviceMemory::withRange(fVideo.v_baseAddr, (IOByteCount)w * 4 * h);
}

IODeviceMemory *XnuAppleIntelFramebuffer::getVRAMRange()
{
	return IODeviceMemory::withRange(fVideo.v_baseAddr, (IOByteCount)fVideo.v_rowBytes * fVideo.v_height);
}""",
     """IODeviceMemory *XnuAppleIntelFramebuffer::getApertureRange(IOPixelAperture aperture)
{
	uint32_t w = 0, h = 0;
	if (aperture != kIOFBSystemAperture || !sizeOf(fMode, &w, &h)) return nullptr;
	IOByteCount len = scaledIndex(fMode) >= 0 || turnedLarger(fMode) >= 0 ? (IOByteCount)fVideo.v_rowBytes * fVideo.v_height : (IOByteCount)w * 4 * h;
	return IODeviceMemory::withRange(fVideo.v_baseAddr, len);
}

IODeviceMemory *XnuAppleIntelFramebuffer::getVRAMRange()
{
	IOByteCount fbLen = (IOByteCount)fVideo.v_rowBytes * fVideo.v_height;
	return IODeviceMemory::withRange(fVideo.v_baseAddr, fbLen > (64ULL << 20) ? fbLen : (64ULL << 20));
}""",1),
    ("""IOItemCount XnuAppleIntelFramebuffer::getDisplayModeCount()
{
	uint32_t w, h;
	IOItemCount n = sizeOf(kOwnModeID, &w, &h) ? 1 : 0;
	for (uint32_t i = 0; i < kSizeCount; i++)
		if (sizeOf((IODisplayModeID)i + 1, &w, &h)) n++;
	return n;
}

IOReturn XnuAppleIntelFramebuffer::getDisplayModes(IODisplayModeID *allDisplayModes)
{
	if (!allDisplayModes) return kIOReturnBadArgument;
	uint32_t w, h;
	for (uint32_t i = 0; i < kSizeCount; i++)
		if (sizeOf((IODisplayModeID)i + 1, &w, &h)) *allDisplayModes++ = (IODisplayModeID)i + 1;
	if (sizeOf(kOwnModeID, &w, &h)) *allDisplayModes = kOwnModeID;
	return kIOReturnSuccess;
}""",
     """IOItemCount XnuAppleIntelFramebuffer::getDisplayModeCount()
{
	uint32_t w, h;
	IOItemCount n = sizeOf(kOwnModeID, &w, &h) ? 1 : 0;
	for (uint32_t i = 0; i < kSizeCount; i++)
		if (sizeOf((IODisplayModeID)i + 1, &w, &h)) n++;
	return n + fScaledCount;
}

IOReturn XnuAppleIntelFramebuffer::getDisplayModes(IODisplayModeID *allDisplayModes)
{
	if (!allDisplayModes) return kIOReturnBadArgument;
	uint32_t w, h;
	for (uint32_t i = 0; i < kSizeCount; i++)
		if (sizeOf((IODisplayModeID)i + 1, &w, &h)) *allDisplayModes++ = (IODisplayModeID)i + 1;
	if (sizeOf(kOwnModeID, &w, &h)) *allDisplayModes++ = kOwnModeID;
	for (uint32_t i = 0; i < fScaledCount; i++)
		*allDisplayModes++ = fScaledID[i];
	return kIOReturnSuccess;
}""",1),
    ("""IOReturn XnuAppleIntelFramebuffer::getTimingInfoForDisplayMode(IODisplayModeID displayMode, IOTimingInformation *info)
{
	uint32_t w = 0, h = 0;
	if (!info || !sizeOf(displayMode, &w, &h)) return kIOReturnBadArgument;
	bzero(info, sizeof(*info));
	info->appleTimingID = 0;
	info->flags = kIODetailedTimingValid;""",
     """IOReturn XnuAppleIntelFramebuffer::getTimingInfoForDisplayMode(IODisplayModeID displayMode, IOTimingInformation *info)
{
	uint32_t w = 0, h = 0;
	if (!info || !sizeOf(displayMode, &w, &h)) return kIOReturnBadArgument;
	bzero(info, sizeof(*info));
	info->appleTimingID = 0;
	info->flags = kIODetailedTimingValid;
	if (isTurned(displayMode)) {
		w = (uint32_t)fVideo.v_width;
		h = (uint32_t)fVideo.v_height;
	}
	int32_t si = scaledIndex(displayMode);
	if (si >= 0) {
		info->flags = kIODetailedTimingValid | kIOScalingInfoValid;
		info->detailedInfo.v2 = fScaled[si];
		return kIOReturnSuccess;
	}""",1),
    ('		IOReturn ret = p1 ? getTimingInfoForDisplayMode(fMode, &info) : kIOReturnBadArgument;\n',
     '		IOReturn ret = p1 ? getTimingInfoForDisplayMode(scaledIndex(fMode) >= 0 ? kOwnModeID : fMode, &info) : kIOReturnBadArgument;\n',1),
    ("""	dw = fManySizes && fVideo.v_width >= kDefaultWidth ? kDefaultWidth : (uint32_t)fVideo.v_width;
	*flags = kDisplayModeValidFlag | kDisplayModeSafeFlag | kDisplayModeBuiltInFlag |
	    (w == dw ? kDisplayModeDefaultFlag : 0) | (w == kPanelWidth || !fManySizes ? kDisplayModeNativeFlag : 0) |
	    (fAccelerated ? kDisplayModeAcceleratorBackedFlag : 0);""",
     """	if (scaledIndex(displayMode) >= 0) {
		*flags = kDisplayModeValidFlag | kDisplayModeSafeFlag | kDisplayModeBuiltInFlag |
		    (fAccelerated ? kDisplayModeAcceleratorBackedFlag : 0);      // without it CoreDisplay leaves the shrinking to the display
		return kIOReturnSuccess;
	}
	dw = fManySizes && fVideo.v_width >= kDefaultWidth ? kDefaultWidth : (uint32_t)fVideo.v_width;
	*flags = kDisplayModeValidFlag | kDisplayModeSafeFlag | kDisplayModeBuiltInFlag |
	    (w == dw ? kDisplayModeDefaultFlag : 0) | (w == kPanelWidth || !fManySizes ? kDisplayModeNativeFlag : 0) |
	    (!fAccelerated ? 0 : turnedLarger(displayMode) >= 0 ? kDisplayModeAcceleratorBackedFlag : bladeBacked());""",1),
    ('	OSSafeReleaseNULL(light);\n	return IOFramebuffer::start(provider);\n',"""	OSSafeReleaseNULL(light);
	if (OSData *calls = provider ? OSDynamicCast(OSData, provider->getProperty("BladePointer")) : nullptr) {
		fPointerPixels = calls->getLength() == sizeof(fPointer) ? (uint32_t *)IOMallocData(256 * 256 * 4) : nullptr;
		if (fPointerPixels) memcpy(&fPointer, calls->getBytesNoCopy(), sizeof(fPointer));
		if (fPointerPixels) fPointerTurned = (uint32_t *)IOMallocData(256 * 256 * 4);
		provider->removeProperty("BladePointer");
	}
	if (OSData *vbl = provider ? OSDynamicCast(OSData, provider->getProperty("BladeVBL")) : nullptr) {
		if (vbl->getLength() == sizeof(fHwVBL)) memcpy(&fHwVBL, vbl->getBytesNoCopy(), sizeof(fHwVBL));
		provider->removeProperty("BladeVBL");
	}
	IOLog("XnuDisplay: pointer drawn by %s, vbl %s\\n", fPointerPixels ? "the screen's chip" : "WindowServer",
	    fHwVBL ? "hardware Pipe A" : "software timer");
	return IOFramebuffer::start(provider);
""",1),
    ("""	uint64_t lastNs = fVBLPeriodNs ? (nowNs - (nowNs % fVBLPeriodNs)) : nowNs;
	if (time) nanoseconds_to_absolutetime(lastNs, time);
""",
     """	uint64_t hwRem = (fHwVBL && fVBLPeriodNs) ? fHwVBL(fVBLPeriodNs, true) : 0;
	uint64_t lastNs = (hwRem && hwRem <= fVBLPeriodNs && nowNs >= fVBLPeriodNs - hwRem)
	    ? (nowNs - (fVBLPeriodNs - hwRem)) : (fVBLPeriodNs ? (nowNs - (nowNs % fVBLPeriodNs)) : nowNs);
	if (time) nanoseconds_to_absolutetime(lastNs, time);
""",1),
    ("""	uint64_t rem = fVBLPeriodNs - (nowNs % fVBLPeriodNs);
	if (rem < 500000ULL) rem += fVBLPeriodNs;
	fVBLTimer->setTimeout((UInt32)rem, kNanosecondScale);
""",
     """	uint64_t rem = (fHwVBL && fVBLPeriodNs) ? fHwVBL(fVBLPeriodNs, false) : 0;
	if (!rem) {
		rem = fVBLPeriodNs - (nowNs % fVBLPeriodNs);
		if (rem < 500000ULL) rem += fVBLPeriodNs;
	}
	fVBLTimer->setTimeout((UInt32)rem, kNanosecondScale);
""",1),
    ('	case kIOHardwareCursorAttribute:\n		*value = 0;\n','	case kIOHardwareCursorAttribute:\n		*value = fPointerPixels ? 1 : 0;\n',1),
    ('OSDefineMetaClassAndStructors(XnuAppleIntelFramebuffer, IOFramebuffer)\n',"""OSDefineMetaClassAndStructors(XnuAppleIntelFramebuffer, IOFramebuffer)

// IOFramebuffer calls this after it has drawn or removed a pointer in the picture itself.
void XnuAppleIntelFramebuffer::flushCursor()
{
	fPointerDrawn++;
	IOFramebuffer::flushCursor();
}

// macOS's pointer, turned as the desktop is. Under IOFramebuffer's pointer lock, as its two callers.
bool XnuAppleIntelFramebuffer::showPointer()
{
	const uint32_t turn = fPointerTurned ? turnOf(fMode) : 0;
	fPointerTurn = turn;
	if (!turn || !fPointerWide || !fPointerHigh || fPointerWide > 256 || fPointerHigh > 256)
		return fPointer.picture(fPointerPixels, fPointerWide, fPointerHigh);
	pointerTurnedPicture(turn, fPointerPixels, fPointerWide, fPointerHigh, fPointerTurned);
	return fPointer.picture(fPointerTurned, turn & 0x10 ? fPointerHigh : fPointerWide, turn & 0x10 ? fPointerWide : fPointerHigh);
}

IOReturn XnuAppleIntelFramebuffer::setCursorImage(void *image)
{
	if (!fPointerPixels) return kIOReturnUnsupported;
	IOHardwareCursorDescriptor kind = {};
	kind.majorVersion = kHardwareCursorDescriptorMajorVersion;
	kind.minorVersion = kHardwareCursorDescriptorMinorVersion;
	kind.width = kind.height = 256;
	kind.bitDepth = 32;
	IOHardwareCursorInfo made = {};
	made.majorVersion = kHardwareCursorInfoMajorVersion;
	made.minorVersion = kHardwareCursorInfoMinorVersion;
	made.hardwareCursorData = (UInt8 *)fPointerPixels;
	bool good = convertCursorImage(image, &kind, &made);
	if (good) {
		fPointerWide = made.cursorWidth;
		fPointerHigh = made.cursorHeight;
		good = showPointer();
	}
	if (good ? fPointerPictures++ < 3 : fPointerRefused++ < 3)
		IOLog("XnuDisplay: pointer picture %ux%u %s\\n", made.cursorWidth, made.cursorHeight, good ? "shown" : "REFUSED");
	return good ? kIOReturnSuccess : kIOReturnUnsupported;
}

IOReturn XnuAppleIntelFramebuffer::validateDetailedTiming(void *description, IOByteCount descripSize)
{
	if (!description) return kIOReturnBadArgument;
	IOFBDisplayModeDescription *desc = nullptr;
	IODetailedTimingInformationV2 *t = nullptr;
	if (descripSize >= sizeof(IOFBDisplayModeDescription)) {
		desc = (IOFBDisplayModeDescription *)description;
		t = &desc->timingInfo.detailedInfo.v2;
	} else if (descripSize >= sizeof(IODetailedTimingInformationV2)) {
		t = (IODetailedTimingInformationV2 *)description;
	} else {
		return kIOReturnBadArgument;
	}
	if (t->horizontalActive != (UInt32)fVideo.v_width || t->verticalActive != (UInt32)fVideo.v_height) {
		if (fValidateLog < 4) {
			fValidateLog++;
			IOLog("XnuDisplay: validateDetailedTiming reject size=%u active=%ux%u scaled=%ux%u\\n",
			    (unsigned)descripSize, (unsigned)t->horizontalActive, (unsigned)t->verticalActive,
			    (unsigned)t->horizontalScaled, (unsigned)t->verticalScaled);
		}
		return kIOReturnUnsupportedMode;
	}
	const uint32_t sw = t->horizontalScaled ? t->horizontalScaled : t->horizontalActive;
	const uint32_t sh = t->verticalScaled ? t->verticalScaled : t->verticalActive;
	if (sw < 640 || sw > 4096 || sh < 480 || sh > 4096) return kIOReturnUnsupportedMode;
	if (desc) {
		desc->info.nominalWidth = sw;
		desc->info.nominalHeight = sh;
		desc->info.refreshRate = (IOFixed1616)(fRefreshHz << 16);
		desc->info.maxDepthIndex = 0;
		desc->info.flags |= kDisplayModeValidFlag | kDisplayModeSafeFlag | kDisplayModeBuiltInFlag |
		    kDisplayModeAlwaysShowFlag | (fAccelerated ? kDisplayModeAcceleratorBackedFlag : 0) |
		    ((sw != t->horizontalActive || sh != t->verticalActive) ? kDisplayModeStretchedFlag : 0);
		desc->info.imageWidth = kPanelWidthMM;
		desc->info.imageHeight = kPanelHeightMM;
	}
	if (fValidateLog < 4) {
		fValidateLog++;
		IOLog("XnuDisplay: validateDetailedTiming OK size=%u active=%ux%u scaled=%ux%u\\n",
		    (unsigned)descripSize, (unsigned)t->horizontalActive, (unsigned)t->verticalActive, sw, sh);
	}
	return kIOReturnSuccess;
}

IOReturn XnuAppleIntelFramebuffer::setDetailedTimings(OSArray *array)
{
	fScaledCount = fScaledOwn;
	if (!array) return kIOReturnSuccess;
	const unsigned count = array->getCount();
	for (unsigned i = 0; i < count && fScaledCount < kMaxScaledModes; i++) {
		OSData *d = OSDynamicCast(OSData, array->getObject(i));
		if (!d) continue;
		IODetailedTimingInformationV2 t = {};
		if (d->getLength() >= sizeof(IOFBDisplayModeDescription)) {
			const IOFBDisplayModeDescription *desc = (const IOFBDisplayModeDescription *)d->getBytesNoCopy();
			t = desc->timingInfo.detailedInfo.v2;
		} else if (d->getLength() >= sizeof(IODetailedTimingInformationV2)) {
			memcpy(&t, d->getBytesNoCopy(), sizeof(t));
		} else {
			continue;
		}
		if (t.horizontalActive != (UInt32)fVideo.v_width || t.verticalActive != (UInt32)fVideo.v_height) continue;
		const uint32_t sw = t.horizontalScaled ? t.horizontalScaled : t.horizontalActive;
		const uint32_t sh = t.verticalScaled ? t.verticalScaled : t.verticalActive;
		if (sw < 640 || sw > 4096 || sh < 480 || sh > 4096) continue;
		if (sw == (uint32_t)fVideo.v_width && sh == (uint32_t)fVideo.v_height) continue;
		const IODisplayModeID mid = t.__reservedA[0] ? (IODisplayModeID)t.__reservedA[0] : (kScaledBaseID + (IODisplayModeID)fScaledCount);
		bool dup = false;
		for (uint32_t j = 0; j < fScaledCount; j++) {
			if (fScaledID[j] == mid || (fScaled[j].horizontalScaled == sw && fScaled[j].verticalScaled == sh)) { dup = true; break; }
		}
		if (!dup) {
			fScaled[fScaledCount] = t;
			fScaledID[fScaledCount] = mid;
			fScaledCount++;
		}
	}
	IOLog("XnuDisplay: setDetailedTimings installed %u/%u scaled HiDPI modes\\n", fScaledCount, count);
	return kIOReturnSuccess;
}

IOReturn XnuAppleIntelFramebuffer::setCursorState(SInt32 x, SInt32 y, bool visible)
{
	if (!fPointerPixels) return kIOReturnUnsupported;
	uint32_t mw = 0, mh = 0;
	const bool onEdge = (turnOf(fMode) & 0x10) != 0;
	const uint32_t pw = (uint32_t)(onEdge ? fVideo.v_height : fVideo.v_width), ph = (uint32_t)(onEdge ? fVideo.v_width : fVideo.v_height);
	if ((scaledIndex(fMode) >= 0 || turnedLarger(fMode) >= 0) && sizeOf(fMode, &mw, &mh) && mw && mh && (mw != pw || mh != ph)) {
		x = (SInt32)((int64_t)x * (int64_t)pw / (int64_t)mw);
		y = (SInt32)((int64_t)y * (int64_t)ph / (int64_t)mh);
	}
	if (fPointerTurn != turnOf(fMode) && fPointerWide && fPointerTurned) showPointer();
	const TurnedPlace at = pointerTurnedPlace(fPointerTurn, x, y, (int32_t)fPointerWide, (int32_t)fPointerHigh, (int32_t)fVideo.v_width, (int32_t)fVideo.v_height);
	fPointer.place(at.x, at.y, visible);
	uint64_t now = 0;
	absolutetime_to_nanoseconds(mach_absolute_time(), &now);
	fPointerMoved++;
	if (now - fPointerTold > 5000000000ULL) {
		fPointerTold = now;
		IOLog("XnuDisplay: pointer placed %u times, %u pictures, %u refused, drawn into the desktop %u times\\n", fPointerMoved,
		    fPointerPictures, fPointerRefused, fPointerDrawn);
	}
	return kIOReturnSuccess;
}
""",1))
SURFACES=(('#include "XnuIntelSurfaceClient.h"\n','#include "XnuIntelSurfaceClient.h"\n#include <IOKit/IOLib.h>\n#include "blade_log.h"\n',1),)
INFO=(('<string>org.xnulinux.XnuCpuMetal</string>','<string>local.blade.BladeMetal</string>',1),
      ('<string>XnuCpuMetal</string>','<string>BladeMetal</string>',2))

# Core Image filters given as text (CIKernel kernelsWithString:; Photo Booth closed at its first one, FishEye, 2026-12-22): the
# compiler did not get the options Core Image adds, and a function could not say what it takes and returns.
PLUGIN+=(("""    [args addObject:xcmQuoteArg([@"-fmodules-cache-path=" stringByAppendingString:""","""    SEL moreSel = sel_registerName("additionalCompilerArguments");
    if (options && [options respondsToSelector:moreSel]) {
        NSString *more = ((id (*)(id, SEL))objc_msgSend)(options, moreSel);
        if ([more isKindOfClass:[NSString class]] && more.length) [args addObject:more];        // already in the compiler's form
    }
    [args addObject:xcmQuoteArg([@"-fmodules-cache-path=" stringByAppendingString:""",1),
 ('static XcmFunction *xcmLookupCIKernelFunction(','#include "function_facts.h"\nstatic XcmFunction *xcmLookupCIKernelFunction(',1),
 ('@implementation XcmLibrary\n',"""@implementation XcmFunction (BladeFacts)
- (NSArray *)bladeFacts {
    static char key;
    @synchronized (self) {
        NSArray *known = objc_getAssociatedObject(self, &key);
        if (!known) {
            blade_facts::Answer a = blade_facts::describe(_library ? _library->_metallibData : nil, _sourceName ?: _name);
            known = a.returns ? @[a.arguments, a.returns] : @[a.arguments];
            objc_setAssociatedObject(self, &key, known, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        return known;
    }
}
- (id)returnType { NSArray *f = [self bladeFacts]; return f.count > 1 ? f[1] : nil; }
- (NSArray *)arguments { return [self bladeFacts][0]; }
@end

@implementation XcmLibrary
""",1))

# Automatic brightness (CoreBrightness' DisplayALSManager) starts only for a display that says which part of its range is usable.
PANEL+=(('		fDisplay->setProperty(fParams, d);\n',"""		if (const OSSymbol *usable = OSSymbol::withCString("usable-linear-brightness")) {
			IODisplay::addParameter(d, usable, 16, kMax);
			usable->release();
		}
		fDisplay->setProperty(fParams, d);
""",1),
# The slider's number and the light's are one light here: when macOS sets one, the other follows (else the slider stays at 100%).
("	if (v) fValue = (SInt32)v;      // 0 is the display going to sleep, not what the user chose\n","""	if (v) {                        // 0 is the display going to sleep, not what the user chose
		fValue = (SInt32)v;
		// in place, as IODisplay::setProperties does with the one it was asked for (its dictionary here holds only that one)
		OSObject *have = fDisplay ? fDisplay->copyProperty(fParams) : nullptr;
		if (OSDictionary *d = OSDynamicCast(OSDictionary, have)) IODisplay::setParameter(d, name == fBrightness ? fLinear : fBrightness, fValue);
		OSSafeReleaseNULL(have);
	}
""",1),)

# Shaders of games from before about 2019 (Frostpunk's light) state an alignment in llvm.memcpy that the library here does not know (metal/old_copy.h).
# Only the copy given to the library changes; the program's own data stays as it is.
PLUGIN+=(("""    Xm2vLibrary *lib = xm2v_library_new_with_data(xd, nsdata.bytes, nsdata.length);
    if (!lib) {
""","""    if (blade_old_copy::possible((const uint8_t *)nsdata.bytes, nsdata.length) && memmem(nsdata.bytes, nsdata.length, "llvm.mem", 8)) {
        NSMutableData *newer = [nsdata mutableCopy];
        if (newer && blade_old_copy::fix((uint8_t *)newer.mutableBytes, newer.length)) nsdata = newer;
    }
    Xm2vLibrary *lib = xm2v_library_new_with_data(xd, nsdata.bytes, nsdata.length);
    if (!lib) {
""",1),('#include "XnuCpuMetalShim.h"\n','#include "XnuCpuMetalShim.h"\n#include "old_copy.h"\n',1))

# The outside monitors (metal/kext/BladeOutside.cpp): screens number 1 and 2 of this driver, each with a display pipe of its own. macOS takes a screen's number from
# its place in the answer to 0x980 and asks 0x921 and 0x711 with that number first (IOPresentment, read from 27.3.1).
ACCELERATOR+=(('#include "blade_copy.h"\nvoid XnuDisplayPipeUserClient::copySurface(','#include "blade_copy.h"\n#include "outside_show.inc"\nvoid XnuDisplayPipeUserClient::copySurface(',1),
    ('struct AGDCClientState_t;\n','#include "outside.h"\nstruct AGDCClientState_t;\n',1),
    ('	IOService *lookupFramebuffer();\n','	IOService *lookupFramebuffer();\n	IOService *fOutside[2] = {};\n	IOService *screenNumber(const unsigned long *in, unsigned long inSize);\n',1),
    ('bool XnuAGDC::start(IOService *provider)\n',"""// The screen that a question's first word names; null: there is none of that number.
IOService *XnuAGDC::screenNumber(const unsigned long *in, unsigned long inSize)
{
	uint32_t number = 0;
	if (in && inSize >= sizeof(number)) memcpy(&number, in, sizeof(number));
	if (number > 2) return nullptr;
	if (!number) return lookupFramebuffer();
	IOService *&place = fOutside[number - 1];
	IOService *known = __atomic_load_n(&place, __ATOMIC_ACQUIRE);
	if (!known) {
		OSDictionary *match = IOService::serviceMatching("BladeOutsideFramebuffer");
		OSIterator *found = match ? IOService::getMatchingServices(match) : nullptr;
		if (match) match->release();
		IOService *now = nullptr;
		while (OSObject *next = found ? found->getNextObject() : nullptr) {
			IOService *one = OSDynamicCast(IOService, next);
			OSNumber *own = one ? OSDynamicCast(OSNumber, one->getProperty("BladeOutsideNumber")) : nullptr;
			if (own && own->unsigned32BitValue() == number - 1) now = one;
		}
		if (now) {
			now->retain();
			if (__atomic_compare_exchange_n(&place, &known, now, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) known = now;
			else now->release();
		}
		if (found) found->release();
	}
	return known;
}

bool XnuAGDC::start(IOService *provider)
""",1),
    ('			memcpy(dst + 0x3c, &fbPtr, sizeof(fbPtr));\n',"""			memcpy(dst + 0x3c, &fbPtr, sizeof(fbPtr));
			for (unsigned long more = 1; more <= 2 && outCap >= 0x44 + 8 * more; more++) {
				IOService *outside = screenNumber(&more, sizeof(more));
				if (!outside) break;    // no empty places
				numFB = (uint32_t)more + 1;
				fbPtr = (uint64_t)(uintptr_t)outside;
				memcpy(dst + 0x30, &numFB, sizeof(numFB));
				memcpy(dst + 0x3c + 8 * more, &fbPtr, sizeof(fbPtr));
			}
""",1),
    ('		IOService *fb = lookupFramebuffer();\n		if (!out || outCap != 0xb0) {\n','		IOService *fb = screenNumber(in, inSize);\n		if (!out || outCap != 0xb0) {\n',1),
    ('	volatile bool fIOSurfaceScanout = false;\n','	volatile bool fIOSurfaceScanout = false;\n	BladeOutsideCalls fOutside[2] {};       // screens 1 and 2, once they were offered\n	volatile uint32_t fOutsideThere = 0;    // a bit each\n',1),
    ('	return IOAccelerator::callPlatformFunction(name, wait, p1, p2, p3, p4);\n',"""	if (name && p1 && name->isEqualTo("BladeOutsideCalls")) {
		const BladeOutsideCalls &calls = *(const BladeOutsideCalls *)p1;
		if (calls.number > 1) return kIOReturnBadArgument;
		if (!(__atomic_load_n(&fOutsideThere, __ATOMIC_ACQUIRE) >> calls.number & 1)) {
			fOutside[calls.number] = calls;
			__atomic_fetch_or(&fOutsideThere, 1u << calls.number, __ATOMIC_ACQ_REL);
		}
		return kIOReturnSuccess;
	}
	return IOAccelerator::callPlatformFunction(name, wait, p1, p2, p3, p4);
""",1),
    ('	void copySurface(IOSurface *surface);\n','	void copySurface(IOSurface *surface);\n	void outsideShow(IOSurface *surface);\n	void outsideRate();\n	bool fOutside = false;                  // this pipe is an outside screen, this one:\n	uint32_t fNumber = 0;\n',1),
    ('	args->scalarOutput[0] = 1; // 1 hardware plane (plane 0)\n',"""	if (pipeIdx > 2 || (pipeIdx && !(fAccel && __atomic_load_n(&fAccel->fOutsideThere, __ATOMIC_ACQUIRE) >> (pipeIdx - 1) & 1))) return kIOReturnUnsupported;
	if (pipeIdx) {
		IOLockLock(fLock);
		fNumber = pipeIdx - 1;
		fOutside = true;
		fScanout = nullptr;                     // nothing of this pipe goes to the built-in screen
		outsideRate();
		IOLockUnlock(fLock);
		IOLog("blade-outside: display pipe %u opened, %u Hz\\n", pipeIdx, fRefreshHz);
	}
	args->scalarOutput[0] = 1; // 1 hardware plane (plane 0)
""",1),
    ('	if (!quick && rem < 500000ULL) rem += fVBLPeriodNs;\n',"""	if (!quick && rem < 500000ULL) rem += fVBLPeriodNs;
	if (!quick && fOutside) {
		const uint64_t left = fAccel->fOutside[fNumber].until(fNumber, fVBLPeriodNs, false);
		if (left) rem = left;
	}
""",1),
    ('	const uint32_t size = fAccel ? fAccel->fScreenSize : 0, w = size >> 16, h = size & 0xffff;\n	if (','	const uint32_t size = fAccel ? fAccel->fScreenSize : 0, w = size >> 16, h = size & 0xffff;\n	if (fOutside || ',1),
    ('	// Only a frame of the whole screen: any other size is a window or an offscreen image, not the display\'s surface.\n',"""	if (fOutside) {
		outsideShow(surf);
		reinterpret_cast<OSObject *>(surf)->release();
		return;
	}
	// Only a frame of the whole screen: any other size is a window or an offscreen image, not the display's surface.
""",1),
    ('		if (!guessed && fAccel && fAccel->fSwapper != this) {\n','		if (!guessed && !fOutside && fAccel && fAccel->fSwapper != this) {\n',1),
    # The built-in screen as the start found it. With an outside screen getConsoleInfo is no use: when WindowServer starts anew, IOGraphics
    # (findConsole) can make the outside one the console, and gives a kernel address: the built-in pipe then had the wrong size and no picture.
    ('	volatile bool fIOSurfaceScanout = false;\n','	volatile bool fIOSurfaceScanout = false;\n	PE_Video fBuiltIn {};\n	bool builtIn(PE_Video *to);\n',1),
    ('	setProperty("MetalPluginName", "BladeMetal");\n','	PE_Video first {};\n	builtIn(&first);\n	setProperty("MetalPluginName", "BladeMetal");\n',1),
    ('bool BladeMetalAccelerator::start(IOService *provider)\n',"""bool BladeMetalAccelerator::builtIn(PE_Video *to)
{
	IOLockLock(fSurfaceLock);
	if (!fBuiltIn.v_baseAddr && !__atomic_load_n(&fOutsideThere, __ATOMIC_ACQUIRE)) {
		PE_Video now {};
		IOPlatformExpert *platform = getPlatform();
		if (platform && platform->getConsoleInfo(&now) == kIOReturnSuccess && now.v_baseAddr && now.v_width && now.v_height) fBuiltIn = now;
	}
	*to = fBuiltIn;
	IOLockUnlock(fSurfaceLock);
	return to->v_baseAddr != 0;
}

bool BladeMetalAccelerator::start(IOService *provider)
""",1),
    ('''	IOPlatformExpert *platform = getPlatform();
	if (platform && platform->getConsoleInfo(&fVideo) == kIOReturnSuccess &&
	    fVideo.v_baseAddr != 0 && fVideo.v_width != 0 && fVideo.v_height != 0) {
''','	if (fAccel->builtIn(&fVideo)) {\n',1))

def changed(path,pairs):
    text=path.read_text()
    for old,new,count in pairs:
        require(text.count(old)==count)
        text=text.replace(old,new)
    return text

# metal2vulkan takes graphics memory in blocks of min(a 16th of the heap, 64 MB) per kind of memory, and from 64 MB up it also keeps
# spare ones ready. On 16 GB that was about 300 MB for each small program. Memory::new, the five places with that 64 MB: (offset in
# the file, bytes before it). Its other tests for "64 MB or more" stay, so there are no spares. A request over half a block still
# gets a block of its own size.
BLOCK=4<<20                         # 16 MB until 2026-12-22; the library itself goes down to 1 MB
BLOCK_SITES=((0x18115c1,'4881fe'),(0x18115f0,'4881fe'),(0x18115f9,'be'),(0x181166c,'4881ff'),(0x1811675,'bf'))

def small_blocks(data):
    """The library with smaller blocks, its ad-hoc signature made right again."""
    data=bytearray(data)
    for at,code in BLOCK_SITES:
        code=bytes.fromhex(code)
        require(data[at:at+len(code)+4]==code+(64<<20).to_bytes(4,'little'))
        data[at+len(code):at+len(code)+4]=BLOCK.to_bytes(4,'little')
    at,left=32,int.from_bytes(data[16:20],'little')
    while int.from_bytes(data[at:at+4],'little')!=0x1d:             # LC_CODE_SIGNATURE
        at+=int.from_bytes(data[at+4:at+8],'little');left-=1
        require(left>0)
    sign=int.from_bytes(data[at+8:at+12],'little')
    word=lambda o:int.from_bytes(data[o:o+4],'big')
    require(word(sign)==0xfade0cc0 and word(sign+8)==1)
    book=sign+word(sign+16)
    require(word(book)==0xfade0c02 and data[book+36:book+40]==bytes((32,2,0,12)))   # SHA-256, pages of 4096
    hashes,limit=book+word(book+16),word(book+32)
    for page in sorted({(a+i)>>12 for a,_ in BLOCK_SITES for i in (0,6)}):
        data[hashes+32*page:hashes+32*page+32]=hashlib.sha256(data[page<<12:min((page+1)<<12,limit)]).digest()
    return bytes(data)

def library(name):
    data=(Path('private/metal')/name).read_bytes()
    require(hashlib.sha256(data).hexdigest().startswith(LIBRARIES[name]))
    if name!='libxnu_m2v.dylib':return data
    ours=Path(OURS[0]).read_bytes()
    require(hashlib.sha256(ours).hexdigest().startswith(OURS[1]))
    return ours

def start_plugin(folder):
    """Starts the compiler; returns its process."""
    source=folder/'XnuCpuMetalPlugin.mm'
    source.write_text(changed(SOURCE/source.name,PLUGIN))
    return subprocess.Popen([CXX,'-O2','-std=c++20','-fobjc-arc','-w',f'-I{SOURCE}','-Itouch','-Imetal','-bundle','-o',folder/'BladeMetal',source,
        'private/metal/libxnu_m2v.dylib','-Wl,-rpath,@loader_path/../Frameworks',f'-F{SDK}/System/Library/PrivateFrameworks',
        *(x for f in ('Foundation','Metal','IOKit','IOSurface','IOGPU') for x in ('-framework',f))])

def start_check(folder):
    return subprocess.Popen([CXX,'-O2','-std=c++20','-fobjc-arc','-Wall','-Wextra','-Werror','-o',folder/'metal-check','metal/metal_check.mm',
        *(x for f in ('Foundation','Metal','IOKit','IOSurface') for x in ('-framework',f))])

def info():
    text=changed(SOURCE/'Info.plist',INFO)
    require(plistlib.loads(text.encode())['CFBundleExecutable']=='BladeMetal')
    return text.encode()

# The Surface Laptop Studio (root_mount --surface): its Iris Xe by name, and its 120 Hz panel (2400x1600) instead of the
# Blade's 240 Hz one.
def for_surface(patches):
    swap={'"Intel UHD Graphics"':'"Intel Iris Xe Graphics"','kDefaultRefreshHz = 240':'kDefaultRefreshHz = 120'}
    out=tuple((old,swap.get(new,new),n) for old,new,n in patches)
    require(sum(a!=b for a,b in zip(patches,out))==(2 if patches is ACCELERATOR else 1))
    if patches is PANEL:
        out+=(('kPanelWidthMM = 344','kPanelWidthMM = 304',1),
              ('kPanelHeightMM = 194','kPanelHeightMM = 203',1),
              # Dippy, 2026-12-22: 1200x800 and 2400x1600 (the panel's own size) and 1600x1067. A new number, so that a
              # remembered old size is not taken for it. 2026-12-27: 1440x960, 1800x1200 and 1920x1280 too; 1600x1067 stays first (its number).
              ('kLarger[] = {{6, 5}, {5, 4}, {7, 5}}','kLarger[] = {{4, 3}, {6, 5}, {3, 2}, {8, 5}}',1),
              ('kScaledBaseID + 100 + ','kScaledBaseID + 110 + ',1))
    return out

# The laptop's screen keeps the size and address it had before an outside screen was offered (BladeThunder::automatic waits for this service). Opened
# by WindowServer after an outside one, getConsoleInfo gave that one's: 3440x1440 for the panel, and no picture.
PANEL+=(('	IOLog("XnuDisplay: pointer drawn by %s, vbl %s\\n", fPointerPixels','	if (IOPlatformExpert *platform = getPlatform()) {\n		if (platform->getConsoleInfo(&fVideo) != kIOReturnSuccess) bzero(&fVideo, sizeof(fVideo));\n	}\n	IOLog("XnuDisplay: pointer drawn by %s, vbl %s\\n", fPointerPixels',1),
    ('	if (!platform || platform->getConsoleInfo(&fVideo) != kIOReturnSuccess ||\n','	if (!platform || (!fVideo.v_baseAddr && platform->getConsoleInfo(&fVideo) != kIOReturnSuccess) ||\n',1),
)

# Outside pictures without a copy (outside_show.inc, thunder/kext/outside.inc). A transaction is told as shown only when the chip has turned to its picture;
# one that was passed over for a newer picture waits for that one, because its end would free the picture that is still on the screen.
ACCELERATOR+=(
    ('	void outsideShow(IOSurface *surface);\n',"""	void outsideShow(IOSurface *surface, uint32_t surfaceID);
	void outsideLatch();
	void outsideWatchLive(uint32_t surfaceID);
	bool fLatch = false;                    // only on fSwapLoop's thread, as the next ones
	uint32_t fDirectLast = 0, fDirectWrong = 0, fHeldCount = 0;
	uint64_t fDarkLast = 0;         // dark_pace.h
	struct { uint64_t block; uint32_t id; } fHeld[8] = {};
""",1),
    ('		outsideShow(surf);\n','		outsideShow(surf, surfaceID);\n',1),
    ("""			if (drawn && !self->fClosed) self->scanoutSurfaceID(swap.surface);
		}
		if (swap.block) {
""","""			if (drawn && !self->fClosed) self->scanoutSurfaceID(swap.surface);
			if (self->fLatch) {
				self->fLatch = false;
				IOLockUnlock(self->fLock);
				self->outsideLatch();
				IOLockLock(self->fLock);
			}
		}
		if ((self->fOutside || self->fDirectLast) && (newerSurface || (self->fHeldCount && !swap.surface)) && self->fHeldCount < 8) {
			if (swap.block) self->fHeld[self->fHeldCount++] = { swap.block, swap.id };
			continue;
		}
		for (uint32_t i = 0; i < self->fHeldCount; i++) {
			if (self->fShownCount == kMaxShown) self->completeShown(1);
			self->fShown[self->fShownCount++] = { self->fHeld[i].block, self->fHeld[i].id };
		}
		self->fHeldCount = 0;
		if (swap.block && !told) {
""",1),
    ("""		if (swap.surface && !newerSurface) {
			IOLockUnlock(self->fLock);
			const bool drawn = self->waitDrawn(swap.surface);
""","""		bool told = false;
		if (swap.surface && !newerSurface && !self->fOutside && bladeFlip.dark) {
			for (;;) {
				uint64_t since = 0;
				absolutetime_to_nanoseconds(mach_absolute_time() - self->fDarkLast, &since);
				const uint32_t wait = bladeDarkWait(bladeFlip.dark(), since / 1000000, self->fAccel && self->fAccel->fOutsideThere, self->fClosed);
				if (!wait) break;
				AbsoluteTime until = 0;
				clock_interval_to_deadline(wait, kMillisecondScale, &until);
				IOLockSleepDeadline(self->fLock, &self->fDarkLast, until, THREAD_UNINT);
			}
			self->fDarkLast = mach_absolute_time();
		}
		if (swap.surface && !newerSurface) {
			// The picture before this one is copied by now (this thread does both), so macOS may have it back and
			// begin the next while the chip still draws this one. That next one waits in fSwaps until this one is through.
			told = swap.block && self->fFastComplete && !self->fOutside && !self->fDirectLast && !self->fHeldCount && bladeFlip.early && bladeFlip.early();
			if (told) {
				// Not before the submission has returned to CoreDisplay: it loses a transaction that is through before that (then nothing is gained).
				uint64_t since = 0, least = bladeFlip.early();
				absolutetime_to_nanoseconds(mach_absolute_time() - swap.at, &since);
				if (since < least) {
					AbsoluteTime until = 0;
					clock_interval_to_deadline((uint32_t)(least - since), kNanosecondScale, &until);
					IOLockSleepDeadline(self->fLock, &self->fHeldCount, until, THREAD_UNINT);
				}
				if (self->fShownCount == kMaxShown) self->completeShown(1);
				self->fShown[self->fShownCount++] = { swap.block, swap.id };
				self->completeShown(self->fShownCount);
			}
			IOLockUnlock(self->fLock);
			const bool drawn = self->waitDrawn(swap.surface);
""",1),
    ("""	OSSafeReleaseNULL(fSwapLoop);
	releaseSurfaceMaps();
	IOUserClient::stop(provider);
""","""	OSSafeReleaseNULL(fSwapLoop);
	if (fOutside && fAccel) fAccel->fOutside[fNumber].home(fNumber);
	releaseSurfaceMaps();
	IOUserClient::stop(provider);
""",1),
)

# About shows IOFBMemorySize, which IOFramebuffer::open takes from getVRAMRange (64 MB, only a window for addresses). The same number as the accelerator's
# "VRAM,totalMB" instead; the range itself stays small.
MEMORY_LABEL="""	using IOFramebuffer::setProperty;
	bool setProperty(const char *key, unsigned long long value, unsigned int bits) override
	{
		// IOGraphics writes the turn down here, before WindowServer looks at the sizes: IOGraphicsLib reads the scaler first of all.
		if (key && !strcmp(key, "IOFBTransform") && fScaler.maxHorizontalPixels) {
			if (value & 0x70) removeProperty(kIOFBScalerInfoKey);
			else if (!propertyExists(kIOFBScalerInfoKey)) IOFramebuffer::setProperty(kIOFBScalerInfoKey, &fScaler, sizeof(fScaler));
		}
		return IOFramebuffer::setProperty(key, key && !strcmp(key, kIOFBMemorySizeKey) ? 1536ULL << 20 : value, bits);
	}
"""
PANEL+=(('	IOReturn validateDetailedTiming(void *description, IOByteCount descripSize) override;\n',MEMORY_LABEL+'	IOReturn validateDetailedTiming(void *description, IOByteCount descripSize) override;\n',1),)

# The laptop's own screen, turned. Bit 0x400 of IOFBProbeOptions makes System Settings offer it; IOGraphics keeps the turn in IOFBTransform and CoreDisplay
# turns the pictures, so nothing here turns (as BladeOutside.cpp, 2026-12-24). Turned, there is one size, the panel's own, with a number for each
# direction, no detailed timing and no scaler: with either of them IOGraphicsLib takes it for one to be scaled and turned by itself. On its edge the size
# is said with width and height changed over, or macOS fits a wide desktop into the tall screen (seen 2026-12-27); the timing stays the panel's. The
# library changes them over by itself only for the other set of numbers (kIOFBSwapAxes, 1). blade-turn=0 and Diagnose Mode (-v) leave all of it out.
PANEL+=(
    ('	IOWorkLoop *fVBLWorkLoop = nullptr;\n',"""	uint32_t turned()                       // what IOGraphics was asked for: 0, 0x30, 0x60, 0x50
	{
		OSObject *said = fCanTurn ? copyProperty("IOFBTransform") : nullptr;
		OSNumber *number = OSDynamicCast(OSNumber, said);
		const uint32_t turn = number ? number->unsigned32BitValue() & 0x70 : 0;
		OSSafeReleaseNULL(said);
		return turn == 0x30 || turn == 0x60 || turn == 0x50 ? turn : 0;
	}
	static_assert(kOwnModeID == 100, "turned_modes.h counts from it");
	static IODisplayModeID turnedMode(uint32_t turn, int32_t larger = -1) { return turnedNumber(turn, larger); }
	static uint32_t turnOf(IODisplayModeID mode) { return turnedBits(mode); }
	static bool isTurned(IODisplayModeID mode) { return turnedStep(mode) != 0; }
	bool fCanTurn = false;
	TimingAsker fAsker {};
	IODisplayScalerInformation fScaler {};
	IOWorkLoop *fVBLWorkLoop = nullptr;
""",1),
    ('		setProperty(kIOFBScalerInfoKey, &scaler, sizeof(scaler));\n',"""		setProperty(kIOFBScalerInfoKey, &scaler, sizeof(scaler));
		fScaler = scaler;
""",1),
    ('	fVBLWorkLoop = IOWorkLoop::workLoop();\n	if (fVBLWorkLoop) {\n',"""	int turnable = 1;
	char word[8];
	PE_parse_boot_argn("blade-turn", &turnable, sizeof(turnable));
	fCanTurn = turnable && fAccelerated && !PE_parse_boot_argn("-v", word, sizeof(word));
	if (fCanTurn) setProperty("IOFBProbeOptions", 0x400ULL, 32);

	fVBLWorkLoop = IOWorkLoop::workLoop();
	if (fVBLWorkLoop) {
""",1),
    ("""	uint32_t tw = (uint32_t)fVideo.v_width, th = (uint32_t)fVideo.v_height;
	if (mode == kOwnModeID) {""","""	uint32_t tw = (uint32_t)fVideo.v_width, th = (uint32_t)fVideo.v_height;
	if (isTurned(mode)) {
		const int32_t larger = turnedLarger(mode);
		if (larger >= (int32_t)fScaledOwn) return false;
		if (larger >= 0) {
			tw = fScaled[larger].horizontalScaled;
			th = fScaled[larger].verticalScaled;
		}
		*w = turnOf(mode) & 0x10 ? th : tw;
		*h = turnOf(mode) & 0x10 ? tw : th;
		return fCanTurn;
	}
	if (mode == kOwnModeID) {""",1),
    ("""IOItemCount XnuAppleIntelFramebuffer::getDisplayModeCount()
{
	uint32_t w, h;
""","""IOItemCount XnuAppleIntelFramebuffer::getDisplayModeCount()
{
	uint32_t w, h;
	if (turned()) return 1 + fScaledOwn;
""",1),
    ("""	if (!allDisplayModes) return kIOReturnBadArgument;
	uint32_t w, h;
""","""	if (!allDisplayModes) return kIOReturnBadArgument;
	uint32_t w, h;
	if (const uint32_t turn = turned()) {
		*allDisplayModes++ = turnedMode(turn);
		for (uint32_t i = 0; i < fScaledOwn; i++) *allDisplayModes++ = turnedMode(turn, (int32_t)i);
		return kIOReturnSuccess;
	}
""",1),
    ("""	info->imageWidth = kPanelWidthMM;
	info->imageHeight = kPanelHeightMM;
""","""	const bool onEdge = (turnOf(displayMode) & 0x10) != 0;
	fAsker.information();
	info->imageWidth = onEdge ? kPanelHeightMM : kPanelWidthMM;
	info->imageHeight = onEdge ? kPanelWidthMM : kPanelHeightMM;
""",1),
    ("""	if (displayMode != fMode) {
		fMode = displayMode;
		tellSize();
""","""	if (displayMode != fMode) {
		if (isTurned(displayMode) || isTurned(fMode)) IOLog("XnuDisplay: turned, %u\\n", (unsigned)turnedStep(displayMode) * 90);
		fMode = displayMode;
		bladePanelTurned = isTurned(displayMode);
		tellSize();
""",1),
    ('	    (w == dw ? kDisplayModeDefaultFlag : 0) |','	    (w == dw || (isTurned(displayMode) && turnedLarger(displayMode) < 0) ? kDisplayModeDefaultFlag : 0) |',1),
    ('	t.dynamicRange = kIODynamicRangeSDR;\n	return kIOReturnSuccess;\n','	t.dynamicRange = kIODynamicRangeSDR;\n	if (isTurned(displayMode) && !fAsker.setup(displayMode)) info->flags = 0;\n	return kIOReturnSuccess;\n',1),
    # IOFramebuffer's own measuring of a refresh goes wrong while turned (metal/kext/turn_refresh.h).
    ('	if (self->fVBLProc) self->fVBLProc(self->fVBLTarget, self->fVBLRef);\n',"""	if (self->fVBLProc) self->fVBLProc(self->fVBLTarget, self->fVBLRef);
	if (isTurned(self->fMode)) bladeTellRefresh(self->priv, self->fVBLDelta);
""",1),
    ('	fVBLEnabled = (state != 0);\n','	fVBLEnabled = (state != 0);\n	if (isTurned(fMode)) bladeTellRefresh(priv, fVBLDelta);\n',1),
    ('	bzero(pixelInfo, sizeof(*pixelInfo));\n','	bzero(pixelInfo, sizeof(*pixelInfo));\n	fAsker.pixels(displayMode);\n',1),
    # Twice as sharp on its edge too: CoreDisplay offers that by itself only from 2048 dots across.
    ('	info->flags = flags | kDisplayModeAlwaysShowFlag;\n','	info->flags = flags | kDisplayModeAlwaysShowFlag | (turnOf(displayMode) & 0x10 ? kDisplayModeValidForHiResFlag : 0);\n',1),
    ('static constexpr unsigned int kLinuxChan = 4;','#include "pointer_turn.h"\n#include "turned_modes.h"\n#include "turn_refresh.h"\nextern volatile bool bladePanelTurned;\nvolatile bool bladePanelTurned;            // BladeMetal.cpp copies a turned screen\'s pictures: CoreDisplay draws into them again too soon\nstatic constexpr unsigned int kLinuxChan = 4;',1),
)

# A picture is copied without fLock (GPT and agy, 2026-12-27): held for the 1 to 2 ms of each copy, it kept back the refresh signal (fireVBL) and the next
# picture (doTransactionEnd). Only fSwapLoop's thread copies, and stop() waits until that thread is out before the maps and the screen's memory go.
ACCELERATOR+=(("""			IOLockLock(self->fLock);
			if (drawn && !self->fClosed) self->scanoutSurfaceID(swap.surface);
			if (self->fLatch) {
				self->fLatch = false;
				IOLockUnlock(self->fLock);
				self->outsideLatch();
				IOLockLock(self->fLock);
			}
""","""			if (drawn && !self->fClosed) self->scanoutSurfaceID(swap.surface);
			if (self->fLatch) {
				self->fLatch = false;
				self->outsideLatch();
			}
			IOLockLock(self->fLock);
""",1),
    ("""	if (!fSurfaceRoot || !fTask || surfaceID == 0) return;
	takeScreenSize();
""","""	if (!fSurfaceRoot || !fTask || surfaceID == 0) return;
	IOLockLock(fLock);
	takeScreenSize();
	IOLockUnlock(fLock);
""",1))

def kext(folder,surface=False):
    """Builds the kernel service; returns its row for collection_probe.build(own=...)."""
    source=folder/'BladeMetal.source'
    shutil.copytree('metal/kext',source)
    for name in ('outside.h','light_words.h'):shutil.copy(f'thunder/kext/{name}',source)
    accelerator,panel=(for_surface(ACCELERATOR),for_surface(PANEL)) if surface else (ACCELERATOR,PANEL)
    (source/'BladeMetal.cpp').write_text(changed(KEXTS/'XnuCpuMetal/XnuCpuMetal.cpp',accelerator))
    (source/'BladePanel.cpp').write_text(changed(KEXTS/'XnuDisplay/XnuDisplay.cpp',panel))
    (source/'BladeSurfaces.cpp').write_text(changed(KEXTS/'XnuCpuMetal/XnuIntelSurfaceClient.cpp',SURFACES))
    shutil.copyfile(KEXTS/'XnuCpuMetal/XnuIntelSurfaceClient.h',source/'XnuIntelSurfaceClient.h')
    llvm_bin = str(Path(shutil.which('clang')).parent) if sys.platform == 'darwin' and shutil.which('clang') else '/usr/bin'
    env=dict(os.environ,LLVM21_BIN=llvm_bin,DVM=str(Path.home()/'w/dvm'))
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,env=env)
    bundle=folder/'BladeMetal.kext'
    about=plistlib.loads((bundle/'Contents/Info.plist').read_bytes())
    data=inspect(str(bundle/'Contents/MacOS/BladeMetal'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,about['CFBundleIdentifier'],dict(path='BladeMetal.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

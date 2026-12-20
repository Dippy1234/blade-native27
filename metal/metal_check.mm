// Does Metal, up to Metal 4, work on the Blade's GPU? Started by gpu-check once Vulkan passed. Every result is compared.
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <IOSurface/IOSurfaceRef.h>
#import <Metal/Metal.h>
#include <signal.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>

static const char *volatile step = "start";
static io_connect_t line_to;
static void tell(const char *line) {
    if (line_to) IOConnectCallStructMethod(line_to, 1, line, strlen(line) + 1, NULL, NULL);
}
static void say(const char *format, ...) {
    char line[400];
    va_list list;
    va_start(list, format);
    vsnprintf(line, sizeof(line), format, list);
    va_end(list);
    printf("metal-check: %s\n", line);
    fflush(stdout);
    char whole[420];
    snprintf(whole, sizeof(whole), "metal: %s", line);
    whole[399] = 0;
    tell(whole);
}
static void late(int) {
    tell("metal: FAIL took more than 120 s at:");
    tell(step);
    _exit(3);
}
static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e6; }
static const char *why(NSError *e) { return e ? e.localizedDescription.UTF8String : "no reason given"; }

static NSString *const kSource = @
"#include <metal_stdlib>\nusing namespace metal;\n"
"kernel void count(device uint *o [[buffer(0)]], uint i [[thread_position_in_grid]]) { o[i] = i * 3 + 1; }\n"
"vertex float4 corner(uint i [[vertex_id]]) { float2 p[3] = {float2(0, -0.5), float2(0.5, 0.5), float2(-0.5, 0.5)}; return float4(p[i], 0, 1); }\n"
"fragment float4 green() { return float4(0, 1, 0, 1); }\n";

static int numbers(const char *name, const uint32_t *o, uint32_t n, double ms) {
    uint32_t right = 0;
    for (uint32_t i = 0; i < n; i++) right += o[i] == i * 3 + 1;
    say("%s %s: %u of %u numbers right, %.1f ms", right == n ? "PASS" : "FAIL", name, right, n, ms);
    return right != n;
}
// BGRA: a green triangle, an eighth of the picture, on blue
static int picture(const char *name, const uint8_t *at, size_t row, uint32_t w, uint32_t h, double frame) {
    uint32_t green = 0, blue = 0, all = w * h;
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
        uint32_t p = ((const uint32_t *)(at + y * row))[x];
        green += p == 0xff00ff00; blue += p == 0xff0000ff;
    }
    const uint32_t off = green > all / 8 ? green - all / 8 : all / 8 - green;
    const bool right = green + blue == all && off < all / 200 + 2;
    say("%s %s %ux%u: %u green, %u blue, %u other; %.2f ms a frame", right ? "PASS" : "FAIL", name, w, h, green, blue, all - green - blue, frame);
    return !right;
}
static bool finish(id<MTLCommandBuffer> c, const char *name) {
    [c commit];
    [c waitUntilCompleted];
    if (c.status == MTLCommandBufferStatusCompleted) return true;
    say("FAIL %s: command buffer status %lu: %s", name, (unsigned long)c.status, why(c.error));
    return false;
}
static void triangle(id<MTLCommandBuffer> c, id<MTLTexture> t, id<MTLRenderPipelineState> p) {
    MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor renderPassDescriptor];
    d.colorAttachments[0].texture = t;
    d.colorAttachments[0].loadAction = MTLLoadActionClear;
    d.colorAttachments[0].storeAction = MTLStoreActionStore;
    d.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 1, 1);
    id<MTLRenderCommandEncoder> e = [c renderCommandEncoderWithDescriptor:d];
    [e setRenderPipelineState:p];
    [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [e endEncoding];
}

static int metal4(id<MTLDevice> d, id<MTLComputePipelineState> count) API_AVAILABLE(macos(26.0)) {
    const uint32_t n = 4096;
    NSError *e = nil;
    double t = now();
    step = "Metal 4 objects";
    id<MTL4CommandQueue> q = [d newMTL4CommandQueue];
    id<MTL4CommandAllocator> a = [d newCommandAllocator];
    id<MTL4CommandBuffer> c = [d newCommandBuffer];
    MTL4ArgumentTableDescriptor *td = [MTL4ArgumentTableDescriptor new];
    td.maxBufferBindCount = 1;
    id<MTL4ArgumentTable> table = [d newArgumentTableWithDescriptor:td error:&e];
    id<MTLResidencySet> set = [d newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&e];
    id<MTLBuffer> b = [d newBufferWithLength:n * 4 options:0];
    if (!q || !a || !c || !table || !set || !b) { say("FAIL Metal 4: an object was not made: %s", why(e)); return 1; }
    memset(b.contents, 0x55, n * 4);
    [set addAllocation:b];
    [set commit];
    [q addResidencySet:set];
    [c beginCommandBufferWithAllocator:a];
    id<MTL4ComputeCommandEncoder> ce = [c computeCommandEncoder];
    [ce setComputePipelineState:count];
    [table setAddress:b.gpuAddress atIndex:0];
    [ce setArgumentTable:table];
    [ce dispatchThreads:MTLSizeMake(n, 1, 1) threadsPerThreadgroup:MTLSizeMake(32, 1, 1)];
    [ce endEncoding];
    [c endCommandBuffer];
    step = "Metal 4 commit";
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block NSError *said = nil;
    MTL4CommitOptions *o = [MTL4CommitOptions new];
    [o addFeedbackHandler:^(id<MTL4CommitFeedback> f) { said = f.error; dispatch_semaphore_signal(done); }];
    [q commit:&c count:1 options:o];
    if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC))) { say("FAIL Metal 4: no answer in 20 s"); return 1; }
    if (said) { say("FAIL Metal 4: %s", why(said)); return 1; }
    return numbers("Metal 4 compute", (const uint32_t *)b.contents, n, now() - t);
}

int main() { @autoreleasepool {
    io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeGPU"));
    if (s) { IOServiceOpen(s, mach_task_self(), 0, &line_to); IOObjectRelease(s); }
    signal(SIGALRM, late);
    alarm(120);
    step = "waiting for the Metal service";
    for (int i = 0; i < 50 && !(s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeMetalAccelerator"))); i++) usleep(100000);
    if (!s) { say("FAIL the Metal service did not start"); return 1; }
    IOObjectRelease(s);
    double t = now();
    step = "MTLCreateSystemDefaultDevice";
    id<MTLDevice> d = MTLCreateSystemDefaultDevice();
    if (!d) { say("FAIL no Metal device"); return 1; }
    say("device %s, Metal 3 %s, Metal 4 %s, %.0f ms", d.name.UTF8String, [d supportsFamily:MTLGPUFamilyMetal3] ? "yes" : "no",
        [d supportsFamily:(MTLGPUFamily)5002] ? "yes" : "no", now() - t);
    NSError *e = nil;
    step = "library from source";
    t = now();
    id<MTLLibrary> lib = [d newLibraryWithSource:kSource options:nil error:&e];
    if (!lib) { say("FAIL shader source: %s", why(e)); return 1; }
    say("shaders compiled, %.0f ms", now() - t);
    step = "pipelines";
    t = now();
    id<MTLComputePipelineState> count = [d newComputePipelineStateWithFunction:[lib newFunctionWithName:@"count"] error:&e];
    if (!count) { say("FAIL compute pipeline: %s", why(e)); return 1; }
    MTLRenderPipelineDescriptor *rd = [MTLRenderPipelineDescriptor new];
    rd.vertexFunction = [lib newFunctionWithName:@"corner"];
    rd.fragmentFunction = [lib newFunctionWithName:@"green"];
    rd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    id<MTLRenderPipelineState> draw = [d newRenderPipelineStateWithDescriptor:rd error:&e];
    if (!draw) { say("FAIL render pipeline: %s", why(e)); return 1; }
    id<MTLCommandQueue> q = [d newCommandQueue];
    say("pipelines made, %.0f ms", now() - t);
    int bad = 0;

    step = "compute";
    const uint32_t n = 65536;
    t = now();
    id<MTLBuffer> b = [d newBufferWithLength:n * 4 options:MTLResourceStorageModeShared];
    memset(b.contents, 0x55, n * 4);
    id<MTLCommandBuffer> c = [q commandBuffer];
    id<MTLComputeCommandEncoder> ce = [c computeCommandEncoder];
    [ce setComputePipelineState:count];
    [ce setBuffer:b offset:0 atIndex:0];
    [ce dispatchThreads:MTLSizeMake(n, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
    [ce endEncoding];
    bad |= finish(c, "compute") ? numbers("compute", (const uint32_t *)b.contents, n, now() - t) : 1;

    step = "triangle";
    const uint32_t w = 2560, h = 1440;
    const size_t row = w * 4;
    MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w height:h mipmapped:NO];
    td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    td.storageMode = MTLStorageModePrivate;
    id<MTLTexture> tex = [d newTextureWithDescriptor:td];
    id<MTLBuffer> out = [d newBufferWithLength:row * h options:MTLResourceStorageModeShared];
    bool good = true;
    t = now();
    for (int i = 0; i < 30 && good; i++) { @autoreleasepool {
        c = [q commandBuffer];
        triangle(c, tex, draw);
        if (i == 29) {
            id<MTLBlitCommandEncoder> be = [c blitCommandEncoder];
            [be copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(w, h, 1)
                toBuffer:out destinationOffset:0 destinationBytesPerRow:row destinationBytesPerImage:row * h];
            [be endEncoding];
        }
        good = finish(c, "triangle");
    } }
    t = (now() - t) / 30;
    bad |= good ? picture("triangle", (const uint8_t *)out.contents, row, w, h, t) : 1;

    // Windows and the screen are IOSurfaces: the way WindowServer will draw.
    step = "window surface";
    NSDictionary *about = @{(id)kIOSurfaceWidth: @(w), (id)kIOSurfaceHeight: @(h), (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfaceBytesPerRow: @(row), (id)kIOSurfacePixelFormat: @(0x42475241u)};
    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)about);
    td.storageMode = MTLStorageModeShared;
    id<MTLTexture> st = surface ? [d newTextureWithDescriptor:td iosurface:surface plane:0] : nil;
    if (!st) { say("FAIL window surface: not made"); bad = 1; } else {
        t = now();
        c = [q commandBuffer];
        triangle(c, st, draw);
        good = finish(c, "window surface");
        t = now() - t;
        IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL);
        bad |= good ? picture("window surface", (const uint8_t *)IOSurfaceGetBaseAddress(surface), IOSurfaceGetBytesPerRow(surface), w, h, t) : 1;
        IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
    }
    step = "Metal 4";
    if (@available(macOS 26.0, *)) bad |= metal4(d, count);
    say("%s", bad ? "RESULT: something FAILED" : "RESULT: ALL PASS");
    return bad;
} }

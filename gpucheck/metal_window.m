// A real window drawn through CAMetalLayer for three seconds: how many pictures came to the screen, and whether the last had the right colour.
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <stdatomic.h>
#define SAY(...) do { printf("window: " __VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
int main(void) { @autoreleasepool {
	alarm(20);
	id<MTLDevice> d = MTLCreateSystemDefaultDevice(); id<MTLCommandQueue> q = [d newCommandQueue]; if (!q) { SAY("FAILED: no device"); return 1; }
	SAY("chip \"%s\"", d.name.UTF8String);
	[NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
	NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(200, 300, 640, 400) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO]; w.title = @"NVIDIA window test (closes by itself)";
	CAMetalLayer *l = [CAMetalLayer layer]; l.device = d; l.pixelFormat = MTLPixelFormatBGRA8Unorm; l.framebufferOnly = NO; l.drawableSize = CGSizeMake(1280, 800);
	w.contentView.wantsLayer = YES; w.contentView.layer = l; [w makeKeyAndOrderFront:nil]; [NSApp finishLaunching];
	NSError *e = nil; id<MTLLibrary> lib = [d newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;\nstruct V { float4 p [[position]]; float4 c; };\nvertex V v(uint i [[vertex_id]], constant float &t [[buffer(0)]]) { float a = t * 2 + i * 2.0944; V o; o.p = float4(sin(a) * 0.5, cos(a) * 0.8, 0, 1); o.c = float4(i == 0, i == 1, i == 2, 1); return o; }\nfragment float4 f(V i [[stage_in]]) { return i.c; }" options:nil error:&e];
	MTLRenderPipelineDescriptor *r = [MTLRenderPipelineDescriptor new]; r.vertexFunction = [lib newFunctionWithName:@"v"]; r.fragmentFunction = [lib newFunctionWithName:@"f"]; r.colorAttachments[0].pixelFormat = l.pixelFormat;
	id<MTLRenderPipelineState> p = [d newRenderPipelineStateWithDescriptor:r error:&e]; if (!p) { SAY("FAILED: %s", e.localizedDescription.UTF8String); return 1; }
	static atomic_int shown, failed; int drawn = 0, none = 0; const CFTimeInterval t0 = CACurrentMediaTime(); id<MTLBuffer> back = [d newBufferWithLength:1280 * 4 options:MTLResourceStorageModeShared]; id<MTLCommandBuffer> last = nil;
	while (CACurrentMediaTime() - t0 < 3) @autoreleasepool {
		NSEvent *ev; while ((ev = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES])) [NSApp sendEvent:ev];
		id<CAMetalDrawable> dr = [l nextDrawable]; if (!dr) { none++; continue; }
		MTLRenderPassDescriptor *pd = [MTLRenderPassDescriptor renderPassDescriptor]; pd.colorAttachments[0].texture = dr.texture; pd.colorAttachments[0].loadAction = MTLLoadActionClear; pd.colorAttachments[0].storeAction = MTLStoreActionStore; pd.colorAttachments[0].clearColor = MTLClearColorMake(0.2, 0.4, 0.6, 1);
		const float t = CACurrentMediaTime() - t0; id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLRenderCommandEncoder> en = [cb renderCommandEncoderWithDescriptor:pd]; [en setRenderPipelineState:p]; [en setVertexBytes:&t length:4 atIndex:0]; [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3]; [en endEncoding];
		id<MTLBlitCommandEncoder> bl = [cb blitCommandEncoder]; [bl copyFromTexture:dr.texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 4, 0) sourceSize:MTLSizeMake(1280, 1, 1) toBuffer:back destinationOffset:0 destinationBytesPerRow:5120 destinationBytesPerImage:5120]; [bl endEncoding];
		[dr addPresentedHandler:^(id<MTLDrawable> x) { if (x.presentedTime > 0) atomic_fetch_add(&shown, 1); }]; [cb addCompletedHandler:^(id<MTLCommandBuffer> x) { if (x.status != MTLCommandBufferStatusCompleted) atomic_fetch_add(&failed, 1); }];
		[cb presentDrawable:dr]; [cb commit]; last = cb; drawn++;
	}
	[last waitUntilCompleted]; [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
	const uint8_t *c = back.contents; const BOOL ok = abs(c[0] - 153) < 3 && abs(c[1] - 102) < 3 && abs(c[2] - 51) < 3;
	SAY("%d pictures drawn in 3 s, %d reported on the screen, %d failed, %d times no picture to draw into; ground colour %s (%d %d %d)", drawn, shown, failed, none, ok ? "right" : "WRONG", c[2], c[1], c[0]);
	SAY("%s", ok && drawn > 30 && !failed ? "WORKS" : "SOMETHING FAILED"); return 0;
} }

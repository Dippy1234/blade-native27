// The same heavy Metal work on whichever chip this process was given (XNU_CPU_METAL_DRIVER names NVK for the NVIDIA one). No window.
// usage: metal-race <file for the picture's bytes>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e6; }
#define SAY(...) do { printf("race: " __VA_ARGS__); printf("\n"); fflush(stdout); fsync(1); } while (0)
static NSString *const kSource = @
"#include <metal_stdlib>\nusing namespace metal;\n"
"struct V { float4 p [[position]]; float2 c; };\n"
"vertex V whole(uint i [[vertex_id]]) { V v; float2 q = float2((i << 1) & 2, i & 2); v.p = float4(q * 2 - 1, 0, 1); v.c = q; return v; }\n"
// integers only: the picture must be the same bit for bit on every chip
"fragment float4 field(V v [[stage_in]], constant uint &turns [[buffer(0)]]) {\n"
"  int2 at = int2(v.p.xy); int cx = at.x * 3 - 5400, cy = at.y * 3 - 2160, x = 0, y = 0; uint n = 0;\n"
"  for (uint i = 0; i < turns; i++) { int xx = (x * x) >> 11, yy = (y * y) >> 11; if (xx + yy < 8192) n++; else { x = 0; y = 0; xx = 0; yy = 0; n += 3; }\n"
"    int t = xx - yy + cx; y = ((x * y) >> 10) + cy; x = t; }\n"
"  return float4(n & 255, (n >> 3) & 255, (n >> 6) & 255, 255) / 255.0; }\n"
"kernel void mix(device float *o [[buffer(0)]], constant uint &turns [[buffer(1)]], uint i [[thread_position_in_grid]]) {\n"
"  float4 a = float4(i & 1023, 1, 2, 3) * 0.001f; for (uint k = 0; k < turns; k++) { a = fma(a, float4(0.999f), a.yzwx * 0.0005f); a = fma(a.wxyz, float4(0.0004f), a); } o[i] = a.x + a.y + a.z + a.w; }\n";
int main(int argc, char **argv) { @autoreleasepool {
	alarm(50);
	id<MTLDevice> d = MTLCreateSystemDefaultDevice();
	if (!d) { SAY("no device"); return 1; }
	const char *with = "?";
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *n = _dyld_get_image_name(i);
		if (strstr(n, "libvulkan_nouveau")) with = "NVIDIA (NVK)";
		else if (strstr(n, "libvulkan_intel") && *with == '?') with = "Intel";
	}
	SAY("device \"%s\", driven by %s", d.name.UTF8String, with);
	NSError *e = nil;
	id<MTLLibrary> lib = [d newLibraryWithSource:kSource options:nil error:&e];
	if (!lib) { SAY("FAILED shaders: %s", e.localizedDescription.UTF8String); return 1; }
	const uint32_t w = 2400, h = 1600;
	MTLRenderPipelineDescriptor *rd = [MTLRenderPipelineDescriptor new];
	rd.vertexFunction = [lib newFunctionWithName:@"whole"];
	rd.fragmentFunction = [lib newFunctionWithName:@"field"];
	rd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
	id<MTLRenderPipelineState> draw = [d newRenderPipelineStateWithDescriptor:rd error:&e];
	if (!draw) { SAY("FAILED render pipeline: %s", e.localizedDescription.UTF8String); return 1; }
	id<MTLComputePipelineState> mix = [d newComputePipelineStateWithFunction:[lib newFunctionWithName:@"mix"] error:&e];
	if (!mix) { SAY("FAILED compute pipeline: %s", e.localizedDescription.UTF8String); return 1; }
	id<MTLCommandQueue> q = [d newCommandQueue];
	MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w height:h mipmapped:NO];
	td.usage = MTLTextureUsageRenderTarget;
	td.storageMode = MTLStorageModePrivate;
	id<MTLTexture> t = [d newTextureWithDescriptor:td];
	id<MTLBuffer> out = [d newBufferWithLength:w * 4 * h options:MTLResourceStorageModeShared];
	const int frames = 24;
	const uint32_t turns = 400;
	double best = 1e9, first = 0, all = 0;
	for (int i = 0; i < frames; i++) { @autoreleasepool {
		id<MTLCommandBuffer> c = [q commandBuffer];
		MTLRenderPassDescriptor *p = [MTLRenderPassDescriptor renderPassDescriptor];
		p.colorAttachments[0].texture = t;
		p.colorAttachments[0].loadAction = MTLLoadActionDontCare;
		p.colorAttachments[0].storeAction = MTLStoreActionStore;
		id<MTLRenderCommandEncoder> r = [c renderCommandEncoderWithDescriptor:p];
		[r setRenderPipelineState:draw];
		[r setFragmentBytes:&turns length:4 atIndex:0];
		[r drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		[r endEncoding];
		if (i == frames - 1) {
			id<MTLBlitCommandEncoder> b = [c blitCommandEncoder];
			[b copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(w, h, 1) toBuffer:out destinationOffset:0 destinationBytesPerRow:w * 4 destinationBytesPerImage:w * 4 * h];
			[b endEncoding];
		}
		const double a = now();
		[c commit];
		[c waitUntilCompleted];
		const double ms = now() - a;
		if (c.status != MTLCommandBufferStatusCompleted) { SAY("FAILED frame %d: %s", i, c.error.localizedDescription.UTF8String); return 1; }
		if (!i) first = ms;
		else if (i < frames - 1) { all += ms; if (ms < best) best = ms; }
	} }
	SAY("picture %ux%u, %u turns a pixel: first %.1f ms, then %.1f ms on average, best %.1f ms", w, h, turns, first, all / (frames - 2), best);
	const uint32_t n = 1 << 20, k = 4000;
	id<MTLBuffer> o = [d newBufferWithLength:n * 4 options:MTLResourceStorageModeShared];
	best = 1e9;
	for (int i = 0; i < 6; i++) {
		id<MTLCommandBuffer> c = [q commandBuffer];
		id<MTLComputeCommandEncoder> ce = [c computeCommandEncoder];
		[ce setComputePipelineState:mix];
		[ce setBuffer:o offset:0 atIndex:0];
		[ce setBytes:&k length:4 atIndex:1];
		[ce dispatchThreads:MTLSizeMake(n, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
		[ce endEncoding];
		const double a = now();
		[c commit];
		[c waitUntilCompleted];
		if (c.status != MTLCommandBufferStatusCompleted) { SAY("FAILED compute: %s", c.error.localizedDescription.UTF8String); return 1; }
		best = MIN(best, now() - a);
	}
	// four numbers a turn, two fused multiply-adds and one multiplication on each: five operations
	SAY("compute: best %.1f ms, about %.2f trillion operations a second", best, (double)n * k * 4 * 5 / best / 1e9);
	SAY("samples %.6f %.6f %.6f", ((float *)o.contents)[1], ((float *)o.contents)[777], ((float *)o.contents)[n - 1]);
	uint64_t sum = 1469598103934665603ull;
	for (size_t i = 0; i < w * (size_t)h; i++) sum = (sum ^ ((uint32_t *)out.contents)[i]) * 1099511628211ull;
	SAY("picture's checksum %016llx", sum);
	if (argc > 1) [[NSData dataWithBytesNoCopy:out.contents length:w * 4 * h freeWhenDone:NO] writeToFile:@(argv[1]) atomically:NO];
	SAY("finished");
	return 0;
} }

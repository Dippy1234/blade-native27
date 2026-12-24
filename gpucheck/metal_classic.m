// Mesh, tile, indirect and dynamic-library work, steps opened with a descriptor, memory of the program's own, barycentrics: each result is compared with the
// right numbers. usage: metal-classic run [nomesh]     (without "run": everything is encoded, nothing is sent to a chip)
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#include <mach/mach.h>
static int bad; static BOOL run;
#define SAY(...) do { printf("classic: " __VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
static void result(const char *what, BOOL ok, const char *detail) { SAY("%s: %s %s", what, !run ? "encoded" : ok ? "right" : "WRONG", run && !ok ? detail : ""); if (run && !ok) bad++; }
static BOOL finish(id<MTLCommandBuffer> cb, const char *what) {
	if (!run) return YES;
	[cb commit]; [cb waitUntilCompleted];
	if (cb.status == MTLCommandBufferStatusCompleted) return YES;
	SAY("%s: FAILED: %s", what, cb.error.localizedDescription.UTF8String ?: "?"); bad++; return NO;
}
static NSString *const kText = @"#include <metal_stdlib>\nusing namespace metal;\n"
"struct V { float4 p [[position]]; };\nstruct P { float4 c [[flat]]; };\nusing M = mesh<V, P, 3, 1, topology::triangle>;\nstruct L { float s; };\n"
"[[object, max_total_threadgroups_per_mesh_grid(1)]] void o(object_data L &l [[payload]], mesh_grid_properties g, constant float &v [[buffer(0)]]) { l.s = v; g.set_threadgroups_per_grid(uint3(1, 1, 1)); }\n"
"[[mesh, max_total_threads_per_threadgroup(1)]] void me(M out, const object_data L &l [[payload]], constant float &w [[buffer(1)]]) { for (uint i = 0; i < 3; i++) { V v; v.p = float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1); out.set_vertex(i, v); out.set_index(i, i); } P q; q.c = float4(l.s, w, 0, 1); out.set_primitive(0, q); out.set_primitive_count(1); }\n"
"struct FI { P q; };\nfragment float4 mf(FI i [[stage_in]]) { return i.q.c; }\n"
"struct IB { float4 c [[color(0)]]; };\nkernel void ti(imageblock<IB, imageblock_layout_implicit> b, ushort2 at [[thread_position_in_threadgroup]]) { IB x = b.read(at); x.c = 1 - x.c; b.write(x, at); }\n"
"vertex V whole(uint i [[vertex_id]]) { V v; v.p = float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1); return v; }\n"
"fragment float4 plain(constant float4 &c [[buffer(0)]]) { return c; }\n"
"fragment float4 bary(float3 b [[barycentric_coord]]) { return float4(b, 1); }\n"
"kernel void twice(device uint *a [[buffer(0)]], uint i [[thread_position_in_grid]]) { a[i] = a[i] * 2 + 1; }\n";
int main(int argc, char **argv) { @autoreleasepool {
	alarm(50);
	run = argc > 1 && !strcmp(argv[1], "run");
	NSError *e = nil;
	id<MTLDevice> d = MTLCreateSystemDefaultDevice();
	printf("driver %s, chip \"%s\"\n", object_getClassName(d), d.name.UTF8String);
	id<MTLLibrary> l = [d newLibraryWithSource:kText options:nil error:&e];
	if (!l) { SAY("FAILED shaders: %s", e.localizedDescription.UTF8String); return 1; }
	id<MTLCommandQueue> q = [d newCommandQueue];
	MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:64 height:64 mipmapped:NO];
	td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite; td.storageMode = MTLStorageModePrivate;
	// what the step draws, read at pixel (48, 16) and compared
	void (^draw)(const char *, id<MTLRenderPipelineState>, BOOL, int, int, int, void (^)(id<MTLRenderCommandEncoder>)) = ^(const char *what, id<MTLRenderPipelineState> p, BOOL tile, int r, int g, int b, void (^body)(id<MTLRenderCommandEncoder>)) {
		if (!p) { SAY("%s: FAILED pipeline: %s", what, e.localizedDescription.UTF8String ?: "?"); bad++; return; }
		id<MTLTexture> t = [d newTextureWithDescriptor:td];
		id<MTLBuffer> out = [d newBufferWithLength:64 * 256 options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cb = [q commandBuffer];
		MTLRenderPassDescriptor *pd = [MTLRenderPassDescriptor renderPassDescriptor];
		pd.colorAttachments[0].texture = t; pd.colorAttachments[0].loadAction = MTLLoadActionClear; pd.colorAttachments[0].storeAction = MTLStoreActionStore; pd.colorAttachments[0].clearColor = MTLClearColorMake(0.2, 0.4, 0.6, 0);
		if (tile) { pd.tileWidth = 16; pd.tileHeight = 16; }
		id<MTLRenderCommandEncoder> en = [cb renderCommandEncoderWithDescriptor:pd];
		if (!en) { SAY("%s: FAILED: no encoder", what); bad++; return; }
		[en setRenderPipelineState:p]; body(en); [en endEncoding];
		id<MTLBlitCommandEncoder> bl = [cb blitCommandEncoderWithDescriptor:[MTLBlitPassDescriptor blitPassDescriptor]];
		if (!bl) { SAY("%s: FAILED: no copy step", what); bad++; return; }
		[bl copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(64, 64, 1) toBuffer:out destinationOffset:0 destinationBytesPerRow:256 destinationBytesPerImage:64 * 256];
		[bl endEncoding];
		if (!finish(cb, what)) return;
		const uint8_t *x = (uint8_t *)out.contents + 16 * 256 + 48 * 4;
		char s[80]; snprintf(s, sizeof s, "(%d %d %d, not %d %d %d)", x[0], x[1], x[2], r, g, b);
		result(what, abs(x[0] - r) < 3 && abs(x[1] - g) < 3 && abs(x[2] - b) < 3, s);
	};
	const float a = 0.5, w = 0.25;
	MTLMeshRenderPipelineDescriptor *md = [MTLMeshRenderPipelineDescriptor new];
	md.objectFunction = [l newFunctionWithName:@"o"]; md.meshFunction = [l newFunctionWithName:@"me"]; md.fragmentFunction = [l newFunctionWithName:@"mf"]; md.colorAttachments[0].pixelFormat = td.pixelFormat; md.payloadMemoryLength = 16;
	id<MTLRenderPipelineState> p = [d newRenderPipelineStateWithMeshDescriptor:md options:0 reflection:nil error:&e];
	if (argc < 3) draw("mesh shaders", p, NO, 128, 64, 0, ^(id<MTLRenderCommandEncoder> en) { [en setObjectBytes:&a length:4 atIndex:0]; [en setMeshBytes:&w length:4 atIndex:1]; [en drawMeshThreadgroups:MTLSizeMake(1, 1, 1) threadsPerObjectThreadgroup:MTLSizeMake(1, 1, 1) threadsPerMeshThreadgroup:MTLSizeMake(1, 1, 1)]; });
	MTLTileRenderPipelineDescriptor *tp = [MTLTileRenderPipelineDescriptor new];
	tp.tileFunction = [l newFunctionWithName:@"ti"]; tp.colorAttachments[0].pixelFormat = td.pixelFormat; tp.threadgroupSizeMatchesTileSize = YES;
	p = [d newRenderPipelineStateWithTileDescriptor:tp options:0 reflection:nil error:&e];
	draw("tile shaders", p, YES, 204, 153, 102, ^(id<MTLRenderCommandEncoder> en) { [en dispatchThreadsPerTile:MTLSizeMake(en.tileWidth, en.tileHeight, 1)]; });
	MTLRenderPipelineDescriptor *rd = [MTLRenderPipelineDescriptor new];
	rd.vertexFunction = [l newFunctionWithName:@"whole"]; rd.fragmentFunction = [l newFunctionWithName:@"bary"]; rd.colorAttachments[0].pixelFormat = td.pixelFormat;
	p = [d newRenderPipelineStateWithDescriptor:rd error:&e];
	draw("barycentrics", p, NO, 64, 97, 95, ^(id<MTLRenderCommandEncoder> en) { [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3]; });
	rd.fragmentFunction = [l newFunctionWithName:@"plain"]; rd.supportIndirectCommandBuffers = YES;
	p = [d newRenderPipelineStateWithDescriptor:rd error:&e];
	MTLIndirectCommandBufferDescriptor *cd = [MTLIndirectCommandBufferDescriptor new];
	cd.commandTypes = MTLIndirectCommandTypeDraw; cd.inheritPipelineState = YES; cd.inheritBuffers = NO; cd.maxVertexBufferBindCount = 1; cd.maxFragmentBufferBindCount = 1;
	id<MTLIndirectCommandBuffer> icb = [d newIndirectCommandBufferWithDescriptor:cd maxCommandCount:2 options:0];
	const float c[4] = {0.1, 0.3, 0.9, 1};
	id<MTLBuffer> cbuf = [d newBufferWithBytes:c length:16 options:0];
	if (!icb) { SAY("indirect draws: FAILED: no buffer"); bad++; } else {
		id<MTLIndirectRenderCommand> i = [icb indirectRenderCommandAtIndex:0];
		[i setFragmentBuffer:cbuf offset:0 atIndex:0]; [i drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3 instanceCount:1 baseInstance:0];
		draw("indirect draws", p, NO, 26, 77, 230, ^(id<MTLRenderCommandEncoder> en) { [en useResource:cbuf usage:MTLResourceUsageRead stages:MTLRenderStageFragment]; [en executeCommandsInBuffer:icb withRange:NSMakeRange(0, 1)]; });
	}
	// Memory of our own, twice through the chip, changed by us in between; with a deallocator and without. What the chip wrote must be in it.
	id<MTLComputePipelineState> two = [d newComputePipelineStateWithFunction:[l newFunctionWithName:@"twice"] error:&e];
	for (int with = 0; with < 2; with++) {
		const size_t n = 1 << 20, k = n / 4;
		vm_address_t at = 0; vm_allocate(mach_task_self(), &at, n, VM_FLAGS_ANYWHERE);
		uint32_t *m = (uint32_t *)at; for (size_t i = 0; i < k; i++) m[i] = (uint32_t)i;
		id<MTLBuffer> b = [d newBufferWithBytesNoCopy:m length:n options:MTLResourceStorageModeShared deallocator:with ? ^(void *x, NSUInteger y) {} : nil];
		const char *what = with ? "own memory, handed over" : "own memory, kept";
		if (!b) { SAY("%s: FAILED: no buffer", what); bad++; continue; }
		size_t wrong = 0;
		for (int turn = 0; turn < 2; turn++) {
			id<MTLCommandBuffer> cb = [q commandBuffer];
			id<MTLComputeCommandEncoder> en = [cb computeCommandEncoderWithDescriptor:[MTLComputePassDescriptor computePassDescriptor]];
			if (!en || !two) { SAY("%s: FAILED: no step", what); bad++; break; }
			[en setComputePipelineState:two]; [en setBuffer:b offset:0 atIndex:0]; [en dispatchThreads:MTLSizeMake(k, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)]; [en endEncoding];
			if (!finish(cb, what)) { wrong++; break; }
			if (run) for (size_t i = 0; i < k; i++) { wrong += m[i] != (uint32_t)i * (turn ? 6 : 2) + (turn ? 3 : 1); if (!turn) m[i] = (uint32_t)i * 3 + 1; }
		}
		char s[80]; snprintf(s, sizeof s, "(%zu of %zu numbers; the same address: %s)", wrong, 2 * k, b.contents == m ? "yes" : "no");
		result(what, wrong == 0, s);
	}
	SAY("%s", bad ? "SOMETHING FAILED" : run ? "ALL RIGHT" : "all encoded, nothing sent");
	return bad != 0;
} }

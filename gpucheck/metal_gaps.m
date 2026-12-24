// Which of Metal's own calls (the public protocols of this macOS) the driver's objects do not answer. Makes objects and encoders; sends no work to a chip.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
static int total, gone;
// The driver puts stand-ins (one empty function for all, XnuCpuMetalShim.h) where it has no function of its own: these count as missing.
static BOOL real(id o, SEL s) {
	if (![o respondsToSelector:s]) return NO;
	IMP i = class_getMethodImplementation(object_getClass(o), s);
	static IMP standIn;
	if (!standIn) { Class c = objc_getClass("XcmBuffer"); SEL x = sel_registerName("_aneIOSurface"); if ([c instancesRespondToSelector:x]) standIn = class_getMethodImplementation(c, x); }
	return i != standIn;
}
static void look(id o, const char *proto) {
	Protocol *p = objc_getProtocol(proto);
	if (!o || !p) { printf("gaps: %s: %s\n", proto, o ? "no such protocol" : "NO OBJECT"); return; }
	NSMutableArray *miss = [NSMutableArray array];
	int n = 0;
	for (int req = 1; req >= 0; req--) {
		unsigned c = 0;
		struct objc_method_description *m = protocol_copyMethodDescriptionList(p, req, YES, &c);
		for (unsigned i = 0; i < c; i++) { n++; if (!real(o, m[i].name)) [miss addObject:NSStringFromSelector(m[i].name)]; }
		free(m);
	}
	total += n; gone += miss.count;
	[miss sortUsingSelector:@selector(compare:)];
	printf("gaps: %s (%s): %d of %d missing\n", proto, class_getName(object_getClass(o)), (int)miss.count, n);
	for (NSString *s in miss) printf("    %s\n", s.UTF8String);
}
int main(void) { @autoreleasepool {
	alarm(40);
	NSError *e = nil;
	id<MTLDevice> d = MTLCreateSystemDefaultDevice();
	look(d, "MTLDevice");
	id<MTLCommandQueue> q = [d newCommandQueue]; look(q, "MTLCommandQueue");
	id<MTLCommandBuffer> cb = [q commandBuffer]; look(cb, "MTLCommandBuffer");
	id<MTLBuffer> b = [d newBufferWithLength:4096 options:0]; look(b, "MTLBuffer"); look(b, "MTLResource");
	MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:64 height:64 mipmapped:NO]; td.usage = 7; td.storageMode = MTLStorageModePrivate;
	id<MTLTexture> t = [d newTextureWithDescriptor:td]; look(t, "MTLTexture");
	id<MTLLibrary> l = [d newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;\nkernel void k(device float *a [[buffer(0)]], uint i [[thread_position_in_grid]]) { a[i] = i; }\nvertex float4 v(uint i [[vertex_id]]) { return float4(i & 1, i >> 1, 0, 1); }\nfragment float4 f() { return 1; }\n" options:nil error:&e];
	look(l, "MTLLibrary");
	id<MTLFunction> k = [l newFunctionWithName:@"k"]; look(k, "MTLFunction");
	id cp = [d newComputePipelineStateWithFunction:k error:&e]; look(cp, "MTLComputePipelineState");
	MTLRenderPipelineDescriptor *rd = [MTLRenderPipelineDescriptor new]; rd.vertexFunction = [l newFunctionWithName:@"v"]; rd.fragmentFunction = [l newFunctionWithName:@"f"]; rd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
	look([d newRenderPipelineStateWithDescriptor:rd error:&e], "MTLRenderPipelineState");
	id ce = [cb computeCommandEncoder]; look(ce, "MTLComputeCommandEncoder"); look(ce, "MTLCommandEncoder"); [ce endEncoding];
	id be = [cb blitCommandEncoder]; look(be, "MTLBlitCommandEncoder"); [be endEncoding];
	MTLRenderPassDescriptor *pd = [MTLRenderPassDescriptor renderPassDescriptor]; pd.colorAttachments[0].texture = t; pd.colorAttachments[0].loadAction = MTLLoadActionClear;
	id re = [cb renderCommandEncoderWithDescriptor:pd]; look(re, "MTLRenderCommandEncoder"); [re endEncoding];
	id pe = !real(cb, @selector(parallelRenderCommandEncoderWithDescriptor:)) ? nil : [cb parallelRenderCommandEncoderWithDescriptor:pd]; look(pe, "MTLParallelRenderCommandEncoder"); [pe endEncoding];
	MTLHeapDescriptor *hd = [MTLHeapDescriptor new]; hd.size = 1 << 20; hd.storageMode = MTLStorageModePrivate;
	look([d newHeapWithDescriptor:hd], "MTLHeap");
	look([d newSamplerStateWithDescriptor:[MTLSamplerDescriptor new]], "MTLSamplerState");
	look([d newSharedEvent], "MTLSharedEvent"); look([d newFence], "MTLFence");
	MTLIndirectCommandBufferDescriptor *id_ = [MTLIndirectCommandBufferDescriptor new]; id_.commandTypes = MTLIndirectCommandTypeDraw; id_.maxVertexBufferBindCount = 2; id_.maxFragmentBufferBindCount = 2;
	id<MTLIndirectCommandBuffer> icb = [d newIndirectCommandBufferWithDescriptor:id_ maxCommandCount:4 options:0]; look(icb, "MTLIndirectCommandBuffer");
	id_.commandTypes = MTLIndirectCommandTypeConcurrentDispatch; id_.maxKernelBufferBindCount = 2;
	look([d newMTL4CommandQueue], "MTL4CommandQueue");
	id c4 = [d newCommandBuffer]; look(c4, "MTL4CommandBuffer");
	look([d newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:&e], "MTL4Compiler");
	MTL4ArgumentTableDescriptor *ad = [MTL4ArgumentTableDescriptor new]; ad.maxBufferBindCount = 4; look([d newArgumentTableWithDescriptor:ad error:&e], "MTL4ArgumentTable");
	id al = [d newCommandAllocator]; look(al, "MTL4CommandAllocator");
	if (c4 && al) { [c4 beginCommandBufferWithAllocator:al]; id x = [c4 computeCommandEncoder]; look(x, "MTL4ComputeCommandEncoder"); [x endEncoding];
		MTL4RenderPassDescriptor *p4 = [MTL4RenderPassDescriptor new]; p4.colorAttachments[0].texture = t; p4.colorAttachments[0].loadAction = MTLLoadActionClear; x = [c4 renderCommandEncoderWithDescriptor:p4]; look(x, "MTL4RenderCommandEncoder"); [x endEncoding];
		x = [c4 machineLearningCommandEncoder]; look(x, "MTL4MachineLearningCommandEncoder"); [x endEncoding]; [c4 endCommandBuffer]; }
	id<MTLLibrary> m = [d newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;\nstruct V { float4 p [[position]]; };\nstruct P { float4 c [[flat]]; };\nusing M = mesh<V, P, 3, 1, topology::triangle>;\nstruct L { float s; };\n"
		"[[object, max_total_threadgroups_per_mesh_grid(1)]] void o(object_data L &l [[payload]], mesh_grid_properties g) { l.s = 0.5; g.set_threadgroups_per_grid(uint3(1, 1, 1)); }\n"
		"[[mesh, max_total_threads_per_threadgroup(1)]] void me(M out, const object_data L &l [[payload]]) { for (uint i = 0; i < 3; i++) { V v; v.p = float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1); out.set_vertex(i, v); out.set_index(i, i); } P q; q.c = l.s; out.set_primitive(0, q); out.set_primitive_count(1); }\n"
		"struct FI { P q; };\nfragment float4 mf(FI i [[stage_in]]) { return i.q.c; }\n"
		"struct IB { float4 c [[color(0)]]; };\nkernel void ti(imageblock<IB, imageblock_layout_implicit> b, ushort2 at [[thread_position_in_threadgroup]]) { IB x = b.read(at); x.c = 1 - x.c; b.write(x, at); }\n"
		"kernel void visible(device float *a [[buffer(0)]], visible_function_table<float(float)> t [[buffer(1)]], uint i [[thread_position_in_grid]]) { a[i] = t[i & 1](a[i]); }\n"
		"fragment float4 bary(float4 p [[position]], float3 b [[barycentric_coord]]) { return float4(b, 1); }\n" options:nil error:&e];
	printf("gaps: shaders with mesh, tile, tables, barycentrics: %s\n", m ? "compiled" : e.localizedDescription.UTF8String);
	if (m) {
		MTLMeshRenderPipelineDescriptor *md = [MTLMeshRenderPipelineDescriptor new];
		md.objectFunction = [m newFunctionWithName:@"o"]; md.meshFunction = [m newFunctionWithName:@"me"]; md.fragmentFunction = [m newFunctionWithName:@"mf"]; md.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
		e = nil; id x = nil; @try { x = [d newRenderPipelineStateWithMeshDescriptor:md options:0 reflection:nil error:&e]; } @catch (NSException *w) { printf("gaps: mesh pipeline: THE PROGRAM WOULD CRASH: %s\n", w.reason.UTF8String); } printf("gaps: mesh pipeline: %s\n", x ? "yes" : e ? e.localizedDescription.UTF8String : "no, without an error");
		MTLTileRenderPipelineDescriptor *tp = [MTLTileRenderPipelineDescriptor new]; tp.tileFunction = [m newFunctionWithName:@"ti"]; tp.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm; tp.threadgroupSizeMatchesTileSize = YES;
		e = nil; x = [d newRenderPipelineStateWithTileDescriptor:tp options:0 reflection:nil error:&e]; printf("gaps: tile pipeline: %s\n", x ? "yes" : e ? e.localizedDescription.UTF8String : "no, without an error");
		e = nil; x = [d newComputePipelineStateWithFunction:[m newFunctionWithName:@"visible"] error:&e]; printf("gaps: function table in a kernel: %s\n", x ? "yes" : e ? e.localizedDescription.UTF8String : "no");
		rd.fragmentFunction = [m newFunctionWithName:@"bary"]; e = nil; x = [d newRenderPipelineStateWithDescriptor:rd error:&e]; printf("gaps: barycentrics: %s\n", x ? "yes" : e ? e.localizedDescription.UTF8String : "no");
	}
#define SAY(s) printf("gaps: says " #s ": %s\n", [d respondsToSelector:@selector(s)] ? (d.s ? "yes" : "no") : "no answer")
	SAY(supportsRaytracing); SAY(supportsRaytracingFromRender); SAY(supportsFunctionPointers); SAY(supportsFunctionPointersFromRender); SAY(supportsDynamicLibraries); SAY(supportsRenderDynamicLibraries); SAY(supportsShaderBarycentricCoordinates); SAY(supportsPrimitiveMotionBlur); SAY(supportsQueryTextureLOD); SAY(supports32BitMSAA); SAY(supportsBCTextureCompression); SAY(supportsPullModelInterpolation); SAY(rasterOrderGroupsSupported); SAY(supports32BitFloatFiltering);
	printf("gaps: families"); for (long f = 1001; f < 5005; f++) if ([d supportsFamily:f]) printf(" %ld", f);
	printf("\ngaps: %d of %d calls missing\n", gone, total);
} return 0; }

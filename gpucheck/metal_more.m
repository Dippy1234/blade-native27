// Tessellation, function tables, ray tracing, drawing from two threads: results compared with the right numbers. Each is tried alone, whatever the driver says it can.
// usage: metal-more          says which chip answers, then one line for each feature
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
static int bad; static id<MTLDevice> d; static id<MTLCommandQueue> q;
#define SAY(...) do { printf("more: " __VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
#define NEED(x, what) if (!(x)) { SAY("%s: FAILED: no %s: %s", name, what, e.localizedDescription.UTF8String ?: "no reason given"); bad++; return; }
static BOOL finish(id<MTLCommandBuffer> cb, const char *name) {
	[cb commit]; [cb waitUntilCompleted];
	if (cb.status == MTLCommandBufferStatusCompleted) return YES;
	SAY("%s: FAILED: %s", name, cb.error.localizedDescription.UTF8String ?: "?"); bad++; return NO;
}
static NSString *const kHead = @"#include <metal_stdlib>\nusing namespace metal;\nstruct V { float4 p [[position]]; float4 c; };\nfragment float4 f(V v [[stage_in]]) { return v.c; }\n";
static id<MTLLibrary> library(NSString *text, NSError **e) { return [d newLibraryWithSource:[kHead stringByAppendingString:text] options:nil error:e]; }
static MTLRenderPassDescriptor *pass(id<MTLTexture> t) {
	MTLRenderPassDescriptor *p = [MTLRenderPassDescriptor renderPassDescriptor];
	p.colorAttachments[0].texture = t; p.colorAttachments[0].loadAction = MTLLoadActionClear; p.colorAttachments[0].storeAction = MTLStoreActionStore;
	return p;
}
static id<MTLTexture> target(void) {
	MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:64 height:64 mipmapped:NO];
	t.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead; t.storageMode = MTLStorageModePrivate;
	return [d newTextureWithDescriptor:t];
}
static id<MTLBuffer> readback(id<MTLCommandBuffer> cb, id<MTLTexture> t) {
	id<MTLBuffer> b = [d newBufferWithLength:64 * 256 options:MTLResourceStorageModeShared];
	id<MTLBlitCommandEncoder> bl = [cb blitCommandEncoder];
	[bl copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(64, 64, 1) toBuffer:b destinationOffset:0 destinationBytesPerRow:256 destinationBytesPerImage:64 * 256];
	[bl endEncoding]; return b;
}
static void pixel(const char *name, id<MTLBuffer> b, int x, int y, int r, int g, int bl) {
	const uint8_t *p = (uint8_t *)b.contents + y * 256 + x * 4;
	const BOOL ok = abs(p[0] - r) < 3 && abs(p[1] - g) < 3 && abs(p[2] - bl) < 3;
	SAY("%s: %s (%d %d %d, should be %d %d %d)", name, ok ? "right" : "WRONG", p[0], p[1], p[2], r, g, bl); bad += !ok;
}
static void compute(const char *name) {
	NSError *e = nil; id<MTLLibrary> l = library(@"kernel void k(device uint *a [[buffer(0)]], uint i [[thread_position_in_grid]]) { a[i] = i * 3 + 1; }", &e); NEED(l, "shader");
	id<MTLComputePipelineState> p = [d newComputePipelineStateWithFunction:[l newFunctionWithName:@"k"] error:&e]; NEED(p, "pipeline");
	id<MTLBuffer> b = [d newBufferWithLength:4096 options:MTLResourceStorageModeShared]; id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLComputeCommandEncoder> en = [cb computeCommandEncoder];
	[en setComputePipelineState:p]; [en setBuffer:b offset:0 atIndex:0]; [en dispatchThreads:MTLSizeMake(1024, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)]; [en endEncoding];
	if (!finish(cb, name)) return;
	int w = 0; for (uint32_t i = 0; i < 1024; i++) w += ((uint32_t *)b.contents)[i] != i * 3 + 1;
	SAY("%s: %s (%d of 1024 wrong)", name, w ? "WRONG" : "right", w); bad += w != 0;
}
static void tessellation(const char *name) {
	NSError *e = nil; id<MTLLibrary> l = library(@"struct C { float4 p [[attribute(0)]]; };\nstruct PI { patch_control_point<C> c; };\n[[patch(quad, 4)]] vertex V t(PI q [[stage_in]], float2 u [[position_in_patch]]) { V v; v.p = mix(mix(q.c[0].p, q.c[1].p, u.x), mix(q.c[3].p, q.c[2].p, u.x), u.y); v.c = float4(u, 0.25, 1); return v; }", &e); NEED(l, "shader");
	MTLRenderPipelineDescriptor *r = [MTLRenderPipelineDescriptor new]; r.vertexFunction = [l newFunctionWithName:@"t"]; r.fragmentFunction = [l newFunctionWithName:@"f"]; r.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
	MTLVertexDescriptor *v = [MTLVertexDescriptor vertexDescriptor]; v.attributes[0].format = MTLVertexFormatFloat4; v.attributes[0].bufferIndex = 0; v.layouts[0].stride = 16; v.layouts[0].stepFunction = MTLVertexStepFunctionPerPatchControlPoint; r.vertexDescriptor = v; r.maxTessellationFactor = 16;
	id<MTLRenderPipelineState> p = [d newRenderPipelineStateWithDescriptor:r error:&e]; NEED(p, "pipeline");
	const float c[16] = {-1, 1, 0, 1, 1, 1, 0, 1, 1, -1, 0, 1, -1, -1, 0, 1}; const uint16_t half4 = 0x4400; MTLQuadTessellationFactorsHalf f; for (int i = 0; i < 4; i++) f.edgeTessellationFactor[i] = half4; f.insideTessellationFactor[0] = f.insideTessellationFactor[1] = half4;
	id<MTLBuffer> fb = [d newBufferWithBytes:&f length:sizeof f options:0], cp = [d newBufferWithBytes:c length:64 options:0]; id<MTLTexture> t = target(); id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLRenderCommandEncoder> en = [cb renderCommandEncoderWithDescriptor:pass(t)];
	[en setRenderPipelineState:p]; [en setVertexBuffer:cp offset:0 atIndex:0]; [en setTessellationFactorBuffer:fb offset:0 instanceStride:0]; [en drawPatches:4 patchStart:0 patchCount:1 patchIndexBuffer:nil patchIndexBufferOffset:0 instanceCount:1 baseInstance:0]; [en endEncoding];
	id<MTLBuffer> b = readback(cb, t); if (finish(cb, name)) pixel(name, b, 48, 16, 193, 66, 64);
}
static void table(const char *name) {
	NSError *e = nil; id<MTLLibrary> l = library(@"[[visible]] float one(float x) { return x + 1; }\n[[visible]] float two(float x) { return x * 10; }\nkernel void k(visible_function_table<float(float)> t [[buffer(0)]], device float *o [[buffer(1)]], uint i [[thread_position_in_grid]]) { o[i] = t[i & 1](float(i)); }", &e); NEED(l, "shader");
	id<MTLFunction> one = [l newFunctionWithName:@"one"], two = [l newFunctionWithName:@"two"]; NEED(one && two, "functions");
	MTLComputePipelineDescriptor *c = [MTLComputePipelineDescriptor new]; c.computeFunction = [l newFunctionWithName:@"k"]; MTLLinkedFunctions *lf = [MTLLinkedFunctions linkedFunctions]; lf.functions = @[one, two]; c.linkedFunctions = lf;
	id<MTLComputePipelineState> p = [d newComputePipelineStateWithDescriptor:c options:0 reflection:nil error:&e]; NEED(p, "pipeline");
	MTLVisibleFunctionTableDescriptor *td = [MTLVisibleFunctionTableDescriptor visibleFunctionTableDescriptor]; td.functionCount = 2; id<MTLVisibleFunctionTable> t = [p newVisibleFunctionTableWithDescriptor:td]; NEED(t, "table");
	id h1 = [p functionHandleWithFunction:one], h2 = [p functionHandleWithFunction:two]; NEED(h1 && h2, "function handles"); [t setFunction:h1 atIndex:0]; [t setFunction:h2 atIndex:1];
	id<MTLBuffer> b = [d newBufferWithLength:256 options:MTLResourceStorageModeShared]; id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLComputeCommandEncoder> en = [cb computeCommandEncoder];
	[en setComputePipelineState:p]; [en setVisibleFunctionTable:t atBufferIndex:0]; [en setBuffer:b offset:0 atIndex:1]; [en dispatchThreads:MTLSizeMake(64, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)]; [en endEncoding];
	if (!finish(cb, name)) return;
	int w = 0; for (int i = 0; i < 64; i++) w += ((float *)b.contents)[i] != (i & 1 ? i * 10.f : i + 1.f);
	SAY("%s: %s (%d of 64 wrong)", name, w ? "WRONG" : "right", w); bad += w != 0;
}
static void rays(const char *name) {
	NSError *e = nil; if (!d.supportsRaytracing) { SAY("%s: the driver says the chip has none", name); return; }
	id<MTLLibrary> l = library(@"kernel void k(raytracing::primitive_acceleration_structure s [[buffer(0)]], device float *o [[buffer(1)]], uint i [[thread_position_in_grid]]) { raytracing::ray r(float3(i < 32 ? 0.2 : 5, 0.2, 0), float3(0, 0, 1)); raytracing::intersector<raytracing::triangle_data> n; auto h = n.intersect(r, s); o[i] = h.type == raytracing::intersection_type::none ? -1 : h.distance; }", &e); NEED(l, "shader");
	id<MTLComputePipelineState> p = [d newComputePipelineStateWithFunction:[l newFunctionWithName:@"k"] error:&e]; NEED(p, "pipeline");
	const float v[9] = {0, 0, 3, 1, 0, 3, 0, 1, 3}; MTLAccelerationStructureTriangleGeometryDescriptor *g = [MTLAccelerationStructureTriangleGeometryDescriptor descriptor]; g.vertexBuffer = [d newBufferWithBytes:v length:36 options:0]; g.vertexStride = 12; g.triangleCount = 1;
	MTLPrimitiveAccelerationStructureDescriptor *a = [MTLPrimitiveAccelerationStructureDescriptor descriptor]; a.geometryDescriptors = @[g]; MTLAccelerationStructureSizes z = [d accelerationStructureSizesWithDescriptor:a]; NEED(z.accelerationStructureSize, "size");
	id<MTLAccelerationStructure> s = [d newAccelerationStructureWithSize:z.accelerationStructureSize]; NEED(s, "structure"); id<MTLBuffer> scratch = [d newBufferWithLength:MAX(z.buildScratchBufferSize, 256ul) options:MTLResourceStorageModePrivate], b = [d newBufferWithLength:256 options:MTLResourceStorageModeShared];
	id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLAccelerationStructureCommandEncoder> ae = [cb accelerationStructureCommandEncoder]; NEED(ae, "building step"); [ae buildAccelerationStructure:s descriptor:a scratchBuffer:scratch scratchBufferOffset:0]; [ae endEncoding];
	id<MTLComputeCommandEncoder> en = [cb computeCommandEncoder]; [en setComputePipelineState:p]; [en setAccelerationStructure:s atBufferIndex:0]; [en setBuffer:b offset:0 atIndex:1]; [en dispatchThreads:MTLSizeMake(64, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)]; [en endEncoding];
	if (!finish(cb, name)) return;
	int w = 0; for (int i = 0; i < 64; i++) w += fabsf(((float *)b.contents)[i] - (i < 32 ? 3.f : -1.f)) > 1e-3f;
	SAY("%s: %s (%d of 64 rays wrong)", name, w ? "WRONG" : "right", w); bad += w != 0;
}
static void parallel(const char *name) {
	NSError *e = nil; id<MTLLibrary> l = library(@"vertex V v(uint i [[vertex_id]], constant float4 &c [[buffer(0)]]) { V o; o.p = float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1); o.c = c; return o; }", &e); NEED(l, "shader");
	MTLRenderPipelineDescriptor *r = [MTLRenderPipelineDescriptor new]; r.vertexFunction = [l newFunctionWithName:@"v"]; r.fragmentFunction = [l newFunctionWithName:@"f"]; r.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm; id<MTLRenderPipelineState> p = [d newRenderPipelineStateWithDescriptor:r error:&e]; NEED(p, "pipeline");
	id<MTLTexture> t = target(); id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLParallelRenderCommandEncoder> pe = [cb parallelRenderCommandEncoderWithDescriptor:pass(t)]; NEED(pe, "parallel step"); id<MTLRenderCommandEncoder> two[2] = {[pe renderCommandEncoder], [pe renderCommandEncoder]}; NEED(two[0] && two[1], "steps inside it");
	id<MTLRenderCommandEncoder> __strong *tw = two;
	dispatch_apply(2, dispatch_get_global_queue(0, 0), ^(size_t i) { const float c[4] = {i ? 0.f : 1.f, i ? 1.f : 0.f, 0, 1}; [tw[i] setRenderPipelineState:p]; [tw[i] setScissorRect:(MTLScissorRect){i ? 32 : 0, 0, 32, 64}]; [tw[i] setVertexBytes:c length:16 atIndex:0]; [tw[i] drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3]; [tw[i] endEncoding]; });
	[pe endEncoding]; id<MTLBuffer> b = readback(cb, t); if (!finish(cb, name)) return;
	pixel("two threads, first half", b, 8, 8, 255, 0, 0); pixel("two threads, second half", b, 48, 8, 0, 255, 0);
}
// The chip reads the size of a calculation, or of a drawing, from memory
static void icompute(const char *name) {
	NSError *e = nil; id<MTLLibrary> l = library(@"kernel void k(device uint *a [[buffer(0)]], uint i [[thread_position_in_grid]]) { a[i] = i * 3 + 1; }", &e); NEED(l, "shader");
	id<MTLComputePipelineState> p = [d newComputePipelineStateWithFunction:[l newFunctionWithName:@"k"] error:&e]; NEED(p, "pipeline");
	const uint32_t n[3] = {4, 1, 1}; id<MTLBuffer> g = [d newBufferWithBytes:n length:12 options:0], b = [d newBufferWithLength:4096 options:MTLResourceStorageModeShared]; id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLComputeCommandEncoder> en = [cb computeCommandEncoder];
	[en setComputePipelineState:p]; [en setBuffer:b offset:0 atIndex:0]; [en dispatchThreadgroupsWithIndirectBuffer:g indirectBufferOffset:0 threadsPerThreadgroup:MTLSizeMake(64, 1, 1)]; [en endEncoding];
	if (!finish(cb, name)) return;
	int w = 0; for (uint32_t i = 0; i < 1024; i++) w += ((uint32_t *)b.contents)[i] != (i < 256 ? i * 3 + 1 : 0);
	SAY("%s: %s (%d of 1024 wrong)", name, w ? "WRONG" : "right", w); bad += w != 0;
}
static void idraw(const char *name) {
	NSError *e = nil; id<MTLLibrary> l = library(@"vertex V v(uint i [[vertex_id]]) { V o; o.p = float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1); o.c = float4(0, 1, 0, 1); return o; }", &e); NEED(l, "shader");
	MTLRenderPipelineDescriptor *r = [MTLRenderPipelineDescriptor new]; r.vertexFunction = [l newFunctionWithName:@"v"]; r.fragmentFunction = [l newFunctionWithName:@"f"]; r.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm; id<MTLRenderPipelineState> p = [d newRenderPipelineStateWithDescriptor:r error:&e]; NEED(p, "pipeline");
	const uint32_t n[4] = {3, 1, 0, 0}; id<MTLBuffer> g = [d newBufferWithBytes:n length:16 options:0]; id<MTLTexture> t = target(); id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLRenderCommandEncoder> en = [cb renderCommandEncoderWithDescriptor:pass(t)];
	[en setRenderPipelineState:p]; [en drawPrimitives:MTLPrimitiveTypeTriangle indirectBuffer:g indirectBufferOffset:0]; [en endEncoding];
	id<MTLBuffer> b = readback(cb, t); if (finish(cb, name)) pixel(name, b, 48, 16, 0, 255, 0);
}
static void meshes(const char *name, BOOL object) {
	NSError *e = nil; id<MTLLibrary> l = library(@"struct P { float4 c [[flat]]; };\nstruct W { float4 p [[position]]; };\nusing M = mesh<W, P, 3, 1, topology::triangle>;\nstruct L { float s; };\nstruct FI { P q; };\nfragment float4 mf(FI i [[stage_in]]) { return i.q.c; }\n"
		"static void tri(M out, float a, float b) { const float x[3] = {-1, 3, -1}, y[3] = {-1, -1, 3}; for (uint i = 0; i < 3; i++) { W v; v.p = float4(x[i], y[i], 0, 1); out.set_vertex(i, v); out.set_index(i, i); } P q; q.c = float4(a, b, 0, 1); out.set_primitive(0, q); out.set_primitive_count(1); }\n"
		"[[object]] void o(object_data L &l [[payload]], mesh_grid_properties g, constant float &v [[buffer(0)]]) { l.s = v; g.set_threadgroups_per_grid(uint3(1, 1, 1)); }\n"
		"[[mesh]] void two(M out, const object_data L &l [[payload]], constant float &w [[buffer(1)]]) { tri(out, l.s, w); }\n[[mesh]] void one(M out, constant float &w [[buffer(1)]]) { tri(out, 0.5, w); }", &e); NEED(l, "shader");
	MTLMeshRenderPipelineDescriptor *m = [MTLMeshRenderPipelineDescriptor new]; if (object) { m.objectFunction = [l newFunctionWithName:@"o"]; m.payloadMemoryLength = 16; } m.meshFunction = [l newFunctionWithName:object ? @"two" : @"one"]; m.fragmentFunction = [l newFunctionWithName:@"mf"]; m.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
	id<MTLRenderPipelineState> p = [d newRenderPipelineStateWithMeshDescriptor:m options:0 reflection:nil error:&e]; NEED(p, "pipeline");
	const float a = 0.5, w = 0.25; id<MTLTexture> t = target(); id<MTLCommandBuffer> cb = [q commandBuffer]; id<MTLRenderCommandEncoder> en = [cb renderCommandEncoderWithDescriptor:pass(t)]; [en setRenderPipelineState:p];
	if (object) [en setObjectBytes:&a length:4 atIndex:0];
	[en setMeshBytes:&w length:4 atIndex:1]; const MTLSize z = MTLSizeMake(1, 1, 1); [en drawMeshThreadgroups:z threadsPerObjectThreadgroup:z threadsPerMeshThreadgroup:z]; [en endEncoding];
	id<MTLBuffer> b = readback(cb, t); if (finish(cb, name)) pixel(name, b, 48, 16, 128, 64, 0);
}
static void mesh1(const char *name) { meshes(name, NO); }
static void mesh2(const char *name) { meshes(name, YES); }
int main(int argc, char **argv) { @autoreleasepool {
	alarm(50);
	d = MTLCreateSystemDefaultDevice(); if (!d) { SAY("FAILED: no device"); return 1; }
	q = [d newCommandQueue]; if (!q) { SAY("FAILED: no queue"); return 1; }
	SAY("driver %s, chip \"%s\"", object_getClassName(d), d.name.UTF8String);
	const char *only = argc > 1 ? argv[1] : "";
	struct { const char *key, *name; void (*f)(const char *); } all[] = {{"compute", "small calculation", compute}, {"tess", "tessellation", tessellation}, {"table", "function table", table}, {"rays", "ray tracing", rays}, {"parallel", "two threads", parallel},
		{"icompute", "calculation sized by the chip", icompute}, {"idraw", "drawing sized by the chip", idraw}, {"mesh1", "mesh shader alone", mesh1}, {"mesh2", "object and mesh shader", mesh2}};
	for (int i = 0; i < 9; i++) if (!*only || !strcmp(only, all[i].key)) @autoreleasepool { all[i].f(all[i].name); }
	SAY("%s", bad ? "SOMETHING FAILED" : "ALL RIGHT"); return bad != 0;
} }

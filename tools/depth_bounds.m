// Does the depth bounds test work? Off-screen, 64x64. The depth picture gets 0.2 on the left half and 0.8 on the right;
// then a full green square is drawn with the bounds given. Only pixels whose stored depth is within the bounds may turn green.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
@protocol Bounds - (void)setDepthTestMinBound:(float)a maxBound:(float)b; @end
static NSString *src = @"#include <metal_stdlib>\nusing namespace metal;\n"
"struct O { float4 p [[position]]; float4 c; };\n"
"vertex O v(uint i [[vertex_id]], constant float4 &r [[buffer(0)]], constant float4 &c [[buffer(1)]]) {"
" float2 q[4] = { float2(r.x,-1), float2(r.y,-1), float2(r.x,1), float2(r.y,1) }; O o; o.p = float4(q[i], r.z, 1); o.c = c; return o; }\n"
"fragment float4 f(O o [[stage_in]]) { return o.c; }\n";
int main(void) { @autoreleasepool {
	id<MTLDevice> d = MTLCreateSystemDefaultDevice(); NSError *e = nil; if (!d) { puts("no device"); return 2; }
	id<MTLLibrary> l = [d newLibraryWithSource:src options:nil error:&e]; if (!l) { printf("library: %s\n", e.description.UTF8String); return 2; }
	MTLRenderPipelineDescriptor *p = [MTLRenderPipelineDescriptor new];
	p.vertexFunction = [l newFunctionWithName:@"v"]; p.fragmentFunction = [l newFunctionWithName:@"f"];
	p.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm; p.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
	id<MTLRenderPipelineState> s = [d newRenderPipelineStateWithDescriptor:p error:&e]; if (!s) { printf("pipeline: %s\n", e.description.UTF8String); return 2; }
	MTLDepthStencilDescriptor *w = [MTLDepthStencilDescriptor new]; w.depthWriteEnabled = YES; w.depthCompareFunction = MTLCompareFunctionAlways;
	MTLDepthStencilDescriptor *n = [MTLDepthStencilDescriptor new];
	id<MTLDepthStencilState> write = [d newDepthStencilStateWithDescriptor:w], none = [d newDepthStencilStateWithDescriptor:n];
	id<MTLCommandQueue> q = [d newCommandQueue]; int bad = 0;
	const struct { float a, b; int left, right; } t[] = { {0,1,1,1}, {0,.5,1,0}, {.5,1,0,1}, {.4,.6,0,0}, {.1,.9,1,1}, {0,1,1,1} };
	for (int once = 0; once < 2; once++) for (unsigned k = 0; k < 6; k++) @autoreleasepool {
		MTLTextureDescriptor *x = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:64 height:64 mipmapped:NO];
		x.usage = MTLTextureUsageRenderTarget; x.storageMode = MTLStorageModeShared; id<MTLTexture> c = [d newTextureWithDescriptor:x];
		x.pixelFormat = MTLPixelFormatDepth32Float; x.storageMode = MTLStorageModePrivate; id<MTLTexture> z = [d newTextureWithDescriptor:x];
		MTLRenderPassDescriptor *r = [MTLRenderPassDescriptor new];
		r.colorAttachments[0].texture = c; r.colorAttachments[0].loadAction = MTLLoadActionClear; r.colorAttachments[0].storeAction = MTLStoreActionStore;
		r.depthAttachment.texture = z; r.depthAttachment.loadAction = MTLLoadActionClear; r.depthAttachment.clearDepth = 1;
		id<MTLCommandBuffer> b = [q commandBuffer]; id<MTLRenderCommandEncoder> g = [b renderCommandEncoderWithDescriptor:r];
		if (![(id)g respondsToSelector:@selector(setDepthTestMinBound:maxBound:)]) { puts("no such call"); return 2; }
		[g setRenderPipelineState:s]; [g setDepthStencilState:write];
		void (^quad)(float, float, float, float) = ^(float l, float rr, float zz, float green) {
			float R[4] = { l, rr, zz, 0 }, C[4] = { 0, green, 0, 1 };
			[g setVertexBytes:R length:16 atIndex:0]; [g setVertexBytes:C length:16 atIndex:1]; [g drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4]; };
		quad(-1, 0, .2, 0); quad(0, 1, .8, 0);
		[g setDepthStencilState:none]; [(id<Bounds>)g setDepthTestMinBound:t[k].a maxBound:t[k].b]; quad(-1, 1, .5, 1);
		[g endEncoding]; [b commit]; [b waitUntilCompleted];
		uint8_t o[64 * 64 * 4]; [c getBytes:o bytesPerRow:256 fromRegion:MTLRegionMake2D(0, 0, 64, 64) mipmapLevel:0];
		int left = o[(32 * 64 + 10) * 4 + 1] > 128, right = o[(32 * 64 + 54) * 4 + 1] > 128, ok = left == t[k].left && right == t[k].right && !b.error; bad += !ok;
		if (!once || !ok) printf("bounds %.1f to %.1f: left %d right %d %s\n", t[k].a, t[k].b, left, right, ok ? "right" : "WRONG");
	}
	printf("%s\n", bad ? "FAILED" : "all right"); return bad != 0;
} }

// SPDX-License-Identifier: GPL-2.0-only
// The calls of Metal that programs of before Metal 4 use and the hosted driver left out: it had put an empty function in their place (work silently not done,
// steps opened with a descriptor answered nil) or none (the program ended). gpucheck/metal_gaps.m lists what is missing. Included after XcmMetal4.inc.mm, whose
// objects do the same for Metal 4's own calls. Not here, for want of anything in libxnu_m2v: ray tracing, tessellation, function tables, counters.
#pragma once

static void bladeRefused(const char *what) {
	static std::atomic<int> said{0};
	if (said.fetch_add(1) < 20) os_log_error(OS_LOG_DEFAULT, "BladeMetal: %{public}s refused in %{public}s: %{public}s", what, getprogname(), xm2v_last_error() ?: "?");
}

// ---- pipelines
struct BladeStageSizes { NSUInteger object, mesh, grid, tile; MTLSize needObject, needMesh, needTile; BOOL whole; };
static char kBladeSizes;
static id bladeSized(Xcm4RenderPipeline *p, const BladeStageSizes &z) {
	objc_setAssociatedObject(p, &kBladeSizes, [NSData dataWithBytes:&z length:sizeof(z)], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	p->_made = [NSMutableDictionary dictionary];
	return p;
}
static BladeStageSizes bladeSizes(id p) {
	BladeStageSizes z = {};
	if (NSData *d = objc_getAssociatedObject(p, &kBladeSizes)) memcpy(&z, d.bytes, sizeof(z));
	return z;
}
static bool bladeTakes(id f) { return [f isKindOfClass:[XcmFunction class]] && ((XcmFunction *)f)->_handle; }

static id bladeMeshPipeline(id self, SEL, MTLMeshRenderPipelineDescriptor *d, MTLPipelineOption, MTLRenderPipelineReflection **refl, NSError **error) NS_RETURNS_RETAINED;
static id bladeMeshPipeline(id self, SEL, MTLMeshRenderPipelineDescriptor *d, MTLPipelineOption, MTLRenderPipelineReflection **refl, NSError **error) {
	if (refl) *refl = nil;
	Xm2vDevice *xd = xcmDeviceHandle(self);
	if (!xd || !bladeTakes(d.meshFunction) || (d.objectFunction && !bladeTakes(d.objectFunction)) || (d.fragmentFunction && !bladeTakes(d.fragmentFunction))) {
		if (error) *error = [NSError errorWithDomain:MTLLibraryErrorDomain code:MTLLibraryErrorInternal userInfo:@{NSLocalizedDescriptionKey: @"Invalid mesh pipeline descriptor"}];
		return nil;
	}
	Xm2vMeshPipelineDesc m = {};
	m.object_function = d.objectFunction ? ((XcmFunction *)d.objectFunction)->_handle : nullptr;
	m.mesh_function = ((XcmFunction *)d.meshFunction)->_handle;
	m.fragment_function = d.fragmentFunction ? ((XcmFunction *)d.fragmentFunction)->_handle : nullptr;
	m.color_attachment_count = 8;
	for (int i = 0; i < 8; i++) {
		MTLRenderPipelineColorAttachmentDescriptor *a = d.colorAttachments[i];
		if (!a || a.pixelFormat == MTLPixelFormatInvalid) continue;
		m.color_attachments[i] = {(uint64_t)a.pixelFormat, (bool)a.isBlendingEnabled, (uint64_t)a.rgbBlendOperation, (uint64_t)a.alphaBlendOperation, (uint64_t)a.sourceRGBBlendFactor,
			(uint64_t)a.destinationRGBBlendFactor, (uint64_t)a.sourceAlphaBlendFactor, (uint64_t)a.destinationAlphaBlendFactor, (uint64_t)a.writeMask};
	}
	m.depth_attachment_pixel_format = d.depthAttachmentPixelFormat;
	m.stencil_attachment_pixel_format = d.stencilAttachmentPixelFormat;
	m.sample_count = MAX(d.rasterSampleCount, 1ul);
	m.alpha_to_coverage = d.isAlphaToCoverageEnabled;
	m.alpha_to_one = d.isAlphaToOneEnabled;
	m.rasterization_enabled = d.isRasterizationEnabled;
	m.support_indirect_command_buffers = d.supportIndirectCommandBuffers;
	m.payload_memory_length = (uint32_t)d.payloadMemoryLength;
	m.max_total_threads_per_object_threadgroup = (uint32_t)d.maxTotalThreadsPerObjectThreadgroup;
	m.max_total_threads_per_mesh_threadgroup = (uint32_t)d.maxTotalThreadsPerMeshThreadgroup;
	m.max_total_threadgroups_per_mesh_grid = (uint32_t)d.maxTotalThreadgroupsPerMeshGrid;
	m.object_tg_multiple_of_width = d.objectThreadgroupSizeIsMultipleOfThreadExecutionWidth;
	m.mesh_tg_multiple_of_width = d.meshThreadgroupSizeIsMultipleOfThreadExecutionWidth;
	Xm2vRenderPipeline *h = xm2v_mesh_pipeline_new(xd, &m);
	if (!h) {
		bladeRefused("a mesh pipeline");
		if (error) *error = xcmError(MTLLibraryErrorDomain, MTLLibraryErrorCompileFailure, "Mesh pipeline failed");
		return nil;
	}
	Xcm4RenderPipeline *p = [[Xcm4RenderPipeline alloc] initWithHandle:h device:self];
	p->_isMesh = YES;
	p->_supportIcb = d.supportIndirectCommandBuffers;
	p.label = d.label;
	return bladeSized(p, {d.maxTotalThreadsPerObjectThreadgroup ?: 128, d.maxTotalThreadsPerMeshThreadgroup ?: 128, d.maxTotalThreadgroupsPerMeshGrid ?: 1024, 0});
}
static void bladeMeshPipelineLater(id self, SEL, MTLMeshRenderPipelineDescriptor *d, MTLPipelineOption o, void (^done)(id, MTLRenderPipelineReflection *, NSError *)) {
	d = [d copy];
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ NSError *e = nil; id p = bladeMeshPipeline(self, nullptr, d, o, nullptr, &e); if (done) done(p, nil, e); });
}
static id bladeTilePipeline(id self, SEL, MTLTileRenderPipelineDescriptor *d, MTLPipelineOption, MTLRenderPipelineReflection **refl, NSError **error) NS_RETURNS_RETAINED;
static id bladeTilePipeline(id self, SEL, MTLTileRenderPipelineDescriptor *d, MTLPipelineOption, MTLRenderPipelineReflection **refl, NSError **error) {
	if (refl) *refl = nil;
	Xm2vDevice *xd = xcmDeviceHandle(self);
	Xm2vRenderPipeline *h = nullptr;
	if (xd && bladeTakes(d.tileFunction)) {
		Xm2vTilePipelineDesc t = {};
		t.tile_function = ((XcmFunction *)d.tileFunction)->_handle;
		t.color_attachment_count = 8;
		for (int i = 0; i < 8; i++) t.color_formats[i] = (uint64_t)d.colorAttachments[i].pixelFormat;
		t.sample_count = MAX(d.rasterSampleCount, 1ul);
		t.threadgroup_size_matches_tile_size = d.threadgroupSizeMatchesTileSize;
		t.max_total_threads_per_threadgroup = (uint32_t)d.maxTotalThreadsPerThreadgroup;
		h = xm2v_tile_pipeline_new(xd, &t);
		if (!h) bladeRefused("a tile pipeline");
	}
	if (!h) {
		if (error) *error = xcmError(MTLLibraryErrorDomain, MTLLibraryErrorCompileFailure, "Tile pipeline failed");
		return nil;
	}
	Xcm4RenderPipeline *p = [[Xcm4RenderPipeline alloc] initWithHandle:h device:self];
	p->_isTile = YES;
	p.label = d.label;
	BladeStageSizes z = {};
	z.tile = d.maxTotalThreadsPerThreadgroup ?: 1024;
	z.whole = d.threadgroupSizeMatchesTileSize;
	return bladeSized(p, z);
}
static id bladeTilePipelineShort(id self, SEL, MTLTileRenderPipelineDescriptor *d, NSError **error) NS_RETURNS_RETAINED;
static id bladeTilePipelineShort(id self, SEL, MTLTileRenderPipelineDescriptor *d, NSError **error) { return bladeTilePipeline(self, nullptr, d, 0, nullptr, error); }
static void bladeTilePipelineLater(id self, SEL, MTLTileRenderPipelineDescriptor *d, MTLPipelineOption o, void (^done)(id, MTLRenderPipelineReflection *, NSError *)) {
	d = [d copy];
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ NSError *e = nil; id p = bladeTilePipeline(self, nullptr, d, o, nullptr, &e); if (done) done(p, nil, e); });
}
// A drawing pipeline that indirect command buffers may name, or that uses dynamic libraries. nil and *mine = NO: an ordinary one, made as before.
static id bladeRenderPipelineEx(id self, MTLRenderPipelineDescriptor *d, NSError **error, BOOL *mine) NS_RETURNS_RETAINED;
static id bladeRenderPipelineEx(id self, MTLRenderPipelineDescriptor *d, NSError **error, BOOL *mine) {
	*mine = d.supportIndirectCommandBuffers || d.vertexPreloadedLibraries.count || d.fragmentPreloadedLibraries.count;
	if (!*mine) return nil;
	MTL4RenderPipelineDynamicLinkingDescriptor *dyn = [MTL4RenderPipelineDynamicLinkingDescriptor new];
	if (d.vertexPreloadedLibraries.count) dyn.vertexLinkingDescriptor.preloadedLibraries = d.vertexPreloadedLibraries;
	if (d.fragmentPreloadedLibraries.count) dyn.fragmentLinkingDescriptor.preloadedLibraries = d.fragmentPreloadedLibraries;
	Xm2vRenderPipeline *h = xcm4MakeRenderPSOEx(self, d, dyn, d.supportIndirectCommandBuffers, 1, error);
	if (!h) { bladeRefused("a pipeline for indirect commands or with dynamic libraries"); return nil; }
	Xcm4RenderPipeline *p = [[Xcm4RenderPipeline alloc] initWithHandle:h device:self];
	p->_supportIcb = d.supportIndirectCommandBuffers;
	p->_made = [NSMutableDictionary dictionary];
	p->_vName = [d.vertexFunction.name copy];
	p->_fName = [d.fragmentFunction.name copy];
	p->_blendEnabled = d.colorAttachments[0].isBlendingEnabled;
	p->_writeMask = d.colorAttachments[0].writeMask;
	p.label = d.label;
	return p;
}
static Xm2vComputePipeline *bladeComputeEx(id self, MTLComputePipelineDescriptor *d, const std::vector<Xm2vFunction *> &pub, const std::vector<Xm2vFunction *> &priv) {
	std::vector<Xm2vDynamicLibrary *> libs;
	for (id l in d.preloadedLibraries) if ([l isKindOfClass:[Xcm4DynamicLibrary class]] && ((Xcm4DynamicLibrary *)l)->_handle) libs.push_back(((Xcm4DynamicLibrary *)l)->_handle);
	return xm2v_compute_pipeline_new_ex(xcmDeviceHandle(self), ((XcmFunction *)d.computeFunction)->_handle, pub.data(), (uint32_t)pub.size(), priv.data(), (uint32_t)priv.size(),
		libs.data(), (uint32_t)libs.size(), d.supportIndirectCommandBuffers);
}

@implementation XcmRenderPipeline (BladeClassic)
- (NSUInteger)maxTotalThreadsPerObjectThreadgroup { return bladeSizes(self).object; }
- (NSUInteger)maxTotalThreadsPerMeshThreadgroup { return bladeSizes(self).mesh; }
- (NSUInteger)maxTotalThreadgroupsPerMeshGrid { return bladeSizes(self).grid; }
- (NSUInteger)maxTotalThreadsPerThreadgroup { return bladeSizes(self).tile; }
- (NSUInteger)objectThreadExecutionWidth { return bladeSizes(self).object ? 16 : 0; }
- (NSUInteger)meshThreadExecutionWidth { return bladeSizes(self).mesh ? 16 : 0; }
- (BOOL)threadgroupSizeMatchesTileSize { return bladeSizes(self).whole; }
- (NSUInteger)imageblockSampleLength { return 0; }
- (NSUInteger)imageblockMemoryLengthForDimensions:(MTLSize)d { (void)d; return 0; }
// Sizes are returned through memory of the caller's, which the empty function left as it was
- (MTLSize)requiredThreadsPerObjectThreadgroup { return MTLSizeMake(0, 0, 0); }
- (MTLSize)requiredThreadsPerMeshThreadgroup { return MTLSizeMake(0, 0, 0); }
- (MTLSize)requiredThreadsPerTileThreadgroup { return MTLSizeMake(0, 0, 0); }
@end
@implementation XcmComputePipeline (BladeClassic)
- (MTLSize)requiredThreadsPerThreadgroup { return MTLSizeMake(0, 0, 0); }
- (NSUInteger)imageblockMemoryLengthForDimensions:(MTLSize)d { (void)d; return 0; }
@end
@implementation XcmFunction (BladeClassic)
- (BOOL)needsFunctionConstantValues { return NO; }        // a function that stands here has its values
- (MTLPatchType)patchType { return MTLPatchTypeNone; }
- (NSInteger)patchControlPointCount { return -1; }
@end

// ---- opening steps
@implementation XcmCommandBuffer (BladeClassic)
- (id)computeCommandEncoderWithDescriptor:(MTLComputePassDescriptor *)d { (void)d; return [self computeCommandEncoder]; }      // in order, which concurrent dispatch allows
- (id)blitCommandEncoderWithDescriptor:(MTLBlitPassDescriptor *)d { (void)d; return [self blitCommandEncoder]; }
- (id)resourceStateCommandEncoderWithDescriptor:(MTLResourceStatePassDescriptor *)d { (void)d; return [self resourceStateCommandEncoder]; }
@end

static Xm2vIcb *bladeIcb(id b, XcmCommandBuffer *cb) {
	if (![b isKindOfClass:[Xcm4IndirectCommandBuffer class]]) return nullptr;
	[cb retainResource:b];
	return ((Xcm4IndirectCommandBuffer *)b)->_handle;
}
static Xm2vBuffer *bladeBuffer(id b, XcmCommandBuffer *cb) {
	if (![b isKindOfClass:[XcmBuffer class]]) return nullptr;
	[cb retainResource:b];
	return ((XcmBuffer *)b)->_handle;
}
static Xm2vTexture *bladeTexture(id t, XcmCommandBuffer *cb) {
	if (![t isKindOfClass:[XcmTexture class]]) return nullptr;
	XcmTexture *x = (XcmTexture *)t;
	[cb retainResource:x];
	[x syncFromIOSurfaceIfNeeded];
	if (x->_iosurface && (x->_usage & MTLTextureUsageShaderWrite)) [cb markDirtyIOSurfaceTexture:x];
	return x->_handle;
}
static Xm2vSampler *bladeSampler(id s, XcmCommandBuffer *cb) {
	if (![s isKindOfClass:[XcmSampler class]]) return nullptr;
	[cb retainResource:s];
	return ((XcmSampler *)s)->_handle;
}
#define BLADE_DO(what, call) do { if (_handle && !(call)) bladeRefused(what); } while (0)

@implementation XcmComputeEncoder (BladeClassic)
- (MTLDispatchType)dispatchType { return MTLDispatchTypeSerial; }
- (void)memoryBarrierWithScope:(MTLBarrierScope)s { (void)s; }                     // every dispatch waits for the one before
- (void)memoryBarrierWithResources:(const id<MTLResource> *)r count:(NSUInteger)n { (void)r; (void)n; }
- (void)executeCommandsInBuffer:(id<MTLIndirectCommandBuffer>)b withRange:(NSRange)r {
	Xm2vIcb *i = bladeIcb(b, _cmdBuf);
	if (i) BLADE_DO("indirect commands", xm2v_compute_encoder_execute_icb(_handle, i, r.location, r.length));
}
- (void)executeCommandsInBuffer:(id<MTLIndirectCommandBuffer>)b indirectBuffer:(id<MTLBuffer>)range indirectBufferOffset:(NSUInteger)o {
	Xm2vIcb *i = bladeIcb(b, _cmdBuf);
	Xm2vBuffer *r = bladeBuffer(range, _cmdBuf);
	if (i && r) BLADE_DO("indirect commands", xm2v_compute_encoder_execute_icb_indirect(_handle, i, r, o));
}
- (void)setSamplerState:(id<MTLSamplerState>)s lodMinClamp:(float)a lodMaxClamp:(float)b atIndex:(NSUInteger)i {
	if (a > 0 || b < 14) { static std::atomic<bool> said{false}; if (!said.exchange(true)) os_log(OS_LOG_DEFAULT, "BladeMetal: %{public}s: a kernel's sampler keeps its own LOD limits", getprogname()); }
	[self setSamplerState:s atIndex:i];
}
- (void)setSamplerStates:(const id<MTLSamplerState> *)s lodMinClamps:(const float *)a lodMaxClamps:(const float *)b withRange:(NSRange)r {
	for (NSUInteger i = 0; i < r.length; i++) [self setSamplerState:s[i] lodMinClamp:a[i] lodMaxClamp:b[i] atIndex:r.location + i];
}
@end

@implementation XcmBlitEncoder (BladeClassic)
- (void)resetCommandsInBuffer:(id<MTLIndirectCommandBuffer>)b withRange:(NSRange)r {
	Xm2vIcb *i = bladeIcb(b, _cmdBuf);
	if (i) BLADE_DO("clearing indirect commands", xm2v_blit_encoder_reset_icb(_handle, i, r.location, r.length));
}
- (void)copyIndirectCommandBuffer:(id<MTLIndirectCommandBuffer>)from sourceRange:(NSRange)r destination:(id<MTLIndirectCommandBuffer>)to destinationIndex:(NSUInteger)at {
	Xm2vIcb *a = bladeIcb(from, _cmdBuf), *b = bladeIcb(to, _cmdBuf);
	if (a && b) BLADE_DO("copying indirect commands", xm2v_blit_encoder_copy_icb(_handle, a, r.location, r.length, b, at));
}
- (void)optimizeIndirectCommandBuffer:(id<MTLIndirectCommandBuffer>)b withRange:(NSRange)r {
	Xm2vIcb *i = bladeIcb(b, _cmdBuf);
	if (i) BLADE_DO("optimizing indirect commands", xm2v_blit_encoder_optimize_icb(_handle, i, r.location, r.length));
}
@end

// The object, mesh and tile stages' arguments. Bytes go through a small buffer of their own; the last buffer of each place is remembered for its offset alone.
static char kBladePlaces;
#define BLADE_STAGE(Stage, stage) \
- (void)set##Stage##Buffer:(id<MTLBuffer>)b offset:(NSUInteger)o atIndex:(NSUInteger)i { \
	Xm2vBuffer *h = bladeBuffer(b, _cmdBuf); \
	[self bladePlace:@#stage at:i keep:b]; \
	BLADE_DO("a buffer of the " #stage " stage", xm2v_render_encoder_set_##stage##_buffer(_handle, h, h ? o : 0, (uint32_t)i)); } \
- (void)set##Stage##BufferOffset:(NSUInteger)o atIndex:(NSUInteger)i { id b = [self bladePlace:@#stage at:i keep:nil]; if (b) [self set##Stage##Buffer:b offset:o atIndex:i]; } \
- (void)set##Stage##Buffers:(const id<MTLBuffer> *)b offsets:(const NSUInteger *)o withRange:(NSRange)r { for (NSUInteger i = 0; i < r.length; i++) [self set##Stage##Buffer:b[i] offset:o[i] atIndex:r.location + i]; } \
- (void)set##Stage##Bytes:(const void *)p length:(NSUInteger)n atIndex:(NSUInteger)i { if (p && n) [self set##Stage##Buffer:[_device newBufferWithBytes:p length:n options:MTLResourceStorageModeShared] offset:0 atIndex:i]; } \
- (void)set##Stage##Texture:(id<MTLTexture>)t atIndex:(NSUInteger)i { BLADE_DO("a texture of the " #stage " stage", xm2v_render_encoder_set_##stage##_texture(_handle, bladeTexture(t, _cmdBuf), (uint32_t)i)); } \
- (void)set##Stage##Textures:(const id<MTLTexture> *)t withRange:(NSRange)r { for (NSUInteger i = 0; i < r.length; i++) [self set##Stage##Texture:t[i] atIndex:r.location + i]; } \
- (void)set##Stage##SamplerState:(id<MTLSamplerState>)s atIndex:(NSUInteger)i { BLADE_DO("a sampler of the " #stage " stage", xm2v_render_encoder_set_##stage##_sampler(_handle, bladeSampler(s, _cmdBuf), (uint32_t)i)); } \
- (void)set##Stage##SamplerStates:(const id<MTLSamplerState> *)s withRange:(NSRange)r { for (NSUInteger i = 0; i < r.length; i++) [self set##Stage##SamplerState:s[i] atIndex:r.location + i]; } \
- (void)set##Stage##SamplerState:(id<MTLSamplerState>)s lodMinClamp:(float)a lodMaxClamp:(float)b atIndex:(NSUInteger)i { (void)a; (void)b; [self set##Stage##SamplerState:s atIndex:i]; } \
- (void)set##Stage##SamplerStates:(const id<MTLSamplerState> *)s lodMinClamps:(const float *)a lodMaxClamps:(const float *)b withRange:(NSRange)r { (void)a; (void)b; [self set##Stage##SamplerStates:s withRange:r]; }

@implementation XcmRenderEncoder (BladeClassic)
- (id)bladePlace:(NSString *)stage at:(NSUInteger)i keep:(id)b {
	NSMutableDictionary *all = objc_getAssociatedObject(self, &kBladePlaces);
	if (!all) { all = [NSMutableDictionary dictionary]; objc_setAssociatedObject(self, &kBladePlaces, all, OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
	NSString *key = [stage stringByAppendingFormat:@"%lu", (unsigned long)i];
	if (b) all[key] = b;
	return all[key];
}
BLADE_STAGE(Object, object)
BLADE_STAGE(Mesh, mesh)
BLADE_STAGE(Tile, tile)
- (void)setObjectThreadgroupMemoryLength:(NSUInteger)n atIndex:(NSUInteger)i { BLADE_DO("object memory", xm2v_render_encoder_set_object_tg_mem(_handle, n, (uint32_t)i)); }
- (void)setThreadgroupMemoryLength:(NSUInteger)n offset:(NSUInteger)o atIndex:(NSUInteger)i { BLADE_DO("tile memory", xm2v_render_encoder_set_tile_tg_mem(_handle, n, o, (uint32_t)i)); }
- (void)drawMeshThreadgroups:(MTLSize)n threadsPerObjectThreadgroup:(MTLSize)o threadsPerMeshThreadgroup:(MTLSize)m {
	if (_hasPipeline) BLADE_DO("a mesh draw", xm2v_render_encoder_draw_mesh_threadgroups(_handle, n.width, n.height, n.depth, o.width, o.height, o.depth, m.width, m.height, m.depth));
}
- (void)drawMeshThreads:(MTLSize)n threadsPerObjectThreadgroup:(MTLSize)o threadsPerMeshThreadgroup:(MTLSize)m {
	if (_hasPipeline) BLADE_DO("a mesh draw", xm2v_render_encoder_draw_mesh_threads(_handle, n.width, n.height, n.depth, o.width, o.height, o.depth, m.width, m.height, m.depth));
}
- (void)drawMeshThreadgroupsWithIndirectBuffer:(id<MTLBuffer>)b indirectBufferOffset:(NSUInteger)at threadsPerObjectThreadgroup:(MTLSize)o threadsPerMeshThreadgroup:(MTLSize)m {
	Xm2vBuffer *h = bladeBuffer(b, _cmdBuf);
	if (_hasPipeline && h) BLADE_DO("a mesh draw", xm2v_render_encoder_draw_mesh_threadgroups_indirect(_handle, h, at, o.width, o.height, o.depth, m.width, m.height, m.depth));
}
- (void)dispatchThreadsPerTile:(MTLSize)n { if (_hasPipeline) BLADE_DO("a tile dispatch", xm2v_render_encoder_dispatch_threads_per_tile(_handle, n.width, n.height, n.depth)); }
- (NSUInteger)tileWidth { return _handle ? xm2v_render_encoder_tile_width(_handle) : 0; }
- (NSUInteger)tileHeight { return _handle ? xm2v_render_encoder_tile_height(_handle) : 0; }
- (void)executeCommandsInBuffer:(id<MTLIndirectCommandBuffer>)b withRange:(NSRange)r {
	Xm2vIcb *i = bladeIcb(b, _cmdBuf);
	if (i) BLADE_DO("indirect draws", xm2v_render_encoder_execute_icb(_handle, i, r.location, r.length));
}
- (void)executeCommandsInBuffer:(id<MTLIndirectCommandBuffer>)b indirectBuffer:(id<MTLBuffer>)range indirectBufferOffset:(NSUInteger)o {
	Xm2vIcb *i = bladeIcb(b, _cmdBuf);
	Xm2vBuffer *r = bladeBuffer(range, _cmdBuf);
	if (i && r) BLADE_DO("indirect draws", xm2v_render_encoder_execute_icb_indirect(_handle, i, r, o));
}
- (void)setVertexBuffer:(id<MTLBuffer>)b offset:(NSUInteger)o attributeStride:(NSUInteger)s atIndex:(NSUInteger)i {
	if (i < 32) _vbufs[i] = b;
	Xm2vBuffer *h = bladeBuffer(b, _cmdBuf);
	BLADE_DO("a vertex buffer with a stride", xm2v_render_encoder_set_vertex_buffer_with_stride(_handle, h, h ? o : 0, s, (uint32_t)i));
}
- (void)setVertexBuffers:(const id<MTLBuffer> *)b offsets:(const NSUInteger *)o attributeStrides:(const NSUInteger *)s withRange:(NSRange)r {
	for (NSUInteger i = 0; i < r.length; i++) [self setVertexBuffer:b[i] offset:o[i] attributeStride:s[i] atIndex:r.location + i];
}
- (void)setVertexBufferOffset:(NSUInteger)o attributeStride:(NSUInteger)s atIndex:(NSUInteger)i { if (i < 32 && _vbufs[i]) [self setVertexBuffer:_vbufs[i] offset:o attributeStride:s atIndex:i]; }
- (void)setVertexBytes:(const void *)p length:(NSUInteger)n attributeStride:(NSUInteger)s atIndex:(NSUInteger)i {
	if (p && n) [self setVertexBuffer:[_device newBufferWithBytes:p length:n options:MTLResourceStorageModeShared] offset:0 attributeStride:s atIndex:i];
}
- (void)setVertexAmplificationCount:(NSUInteger)n viewMappings:(const MTLVertexAmplificationViewMapping *)m {
	std::vector<Xm2vVertexAmpMapping> v(m ? n : 0);
	for (NSUInteger i = 0; i < v.size(); i++) v[i] = {m[i].viewportArrayIndexOffset, m[i].renderTargetArrayIndexOffset};
	BLADE_DO("vertex amplification", xm2v_render_encoder_set_vertex_amplification_count(_handle, n, v.empty() ? nullptr : v.data(), (uint32_t)v.size()));
}
- (void)setVertexSamplerStates:(const id<MTLSamplerState> *)s lodMinClamps:(const float *)a lodMaxClamps:(const float *)b withRange:(NSRange)r {
	for (NSUInteger i = 0; i < r.length; i++) [self setVertexSamplerState:s[i] lodMinClamp:a[i] lodMaxClamp:b[i] atIndex:r.location + i];
}
- (void)setFragmentSamplerStates:(const id<MTLSamplerState> *)s lodMinClamps:(const float *)a lodMaxClamps:(const float *)b withRange:(NSRange)r {
	for (NSUInteger i = 0; i < r.length; i++) [self setFragmentSamplerState:s[i] lodMinClamp:a[i] lodMaxClamp:b[i] atIndex:r.location + i];
}
@end

// What stopped Geekbench's machine learning: a convolution with the next steps joined to it (Metal Performance Shaders Graph). Encodes; sends the work to the chip only with "run".
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
int main(int argc, char **argv) { @autoreleasepool {
	alarm(110);
	id<MTLDevice> d = MTLCreateSystemDefaultDevice();
	printf("driver %s, chip \"%s\"\n", object_getClassName(d), d.name.UTF8String);
	id<MTLCommandQueue> q = [d newCommandQueue];
	int bad = 0;
	for (int half = 0; half < 2; half++) for (int kind = 0; kind < 4; kind++) { if (argc > 2 && atoi(argv[2]) != half * 4 + kind) continue; @autoreleasepool {
		const MPSDataType t = half ? MPSDataTypeFloat16 : MPSDataTypeFloat32;
		const NSUInteger size = half ? 2 : 4, k = kind == 1 ? 1 : 3, in = kind == 2 ? 32 : 8, out = kind == 2 ? 32 : 16, groups = kind == 2 ? 32 : 1;
		MPSGraph *g = [MPSGraph new];
		MPSGraphTensor *x = [g placeholderWithShape:@[@1, @32, @32, @(in)] dataType:t name:@"x"];
		NSMutableData *w = [NSMutableData dataWithLength:k * k * (in / groups) * out * size];
		for (NSUInteger i = 0; i < w.length / size; i++) if (half) ((__fp16 *)w.mutableBytes)[i] = 0.01f; else ((float *)w.mutableBytes)[i] = 0.01f;
		MPSGraphTensor *f = [g constantWithData:w shape:@[@(k), @(k), @(in / groups), @(out)] dataType:t];
		MPSGraphConvolution2DOpDescriptor *c = [MPSGraphConvolution2DOpDescriptor descriptorWithStrideInX:1 strideInY:1 dilationRateInX:1 dilationRateInY:1 groups:groups
			paddingStyle:MPSGraphPaddingStyleTF_SAME dataLayout:MPSGraphTensorNamedDataLayoutNHWC weightsLayout:MPSGraphTensorNamedDataLayoutHWIO];
		MPSGraphTensor *y = [g convolution2DWithSourceTensor:x weightsTensor:f descriptor:c name:nil];
		y = [g additionWithPrimaryTensor:y secondaryTensor:[g constantWithScalar:0.5 dataType:t] name:nil];
		if (kind != 3) y = [g reLUWithTensor:y name:nil];
		else y = [g sigmoidWithTensor:y name:nil];
		id<MTLBuffer> b = [d newBufferWithLength:32 * 32 * in * size options:MTLResourceStorageModeShared];
		for (NSUInteger i = 0; i < 32 * 32 * in; i++) if (half) ((__fp16 *)b.contents)[i] = 1; else ((float *)b.contents)[i] = 1;
		MPSGraphTensorData *feed = [[MPSGraphTensorData alloc] initWithMTLBuffer:b shape:@[@1, @32, @32, @(in)] dataType:t];
		printf("conv: %s kind %d ...\n", half ? "half" : "float", kind); fflush(stdout);
		MPSCommandBuffer *cb = [MPSCommandBuffer commandBufferFromCommandQueue:q];
		NSDictionary *r = [g encodeToCommandBuffer:cb feeds:@{x: feed} targetTensors:@[y] targetOperations:nil executionDescriptor:nil];
		if (argc > 1) {
			[cb commit]; [cb waitUntilCompleted];
			float o[64 * 32 * 32]; uint16_t h[1]; (void)h;
			static char raw[32 * 32 * 64 * 4];
			[[r[y] mpsndarray] readBytes:raw strideBytes:nil];
			const NSUInteger mid = (16 * 32 + 16) * out;
			const float got = half ? ((__fp16 *)raw)[mid] : ((float *)raw)[mid], sum = k * k * (in / groups) * 0.01f + 0.5f, want = kind == 3 ? 1 / (1 + expf(-sum)) : sum;
			const int ok = fabsf(got - want) < 0.01f; bad |= !ok; (void)o;
			printf("conv: %s, got %.4f, should be %.4f\n", ok ? "right" : "WRONG", got, want);
		} else printf("conv: encoded\n");
		fflush(stdout);
	} }
	printf(bad ? "conv: WRONG ANSWERS\n" : "conv: finished\n");
	return bad;
} }

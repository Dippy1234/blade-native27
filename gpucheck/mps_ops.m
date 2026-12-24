// Many steps of Metal Performance Shaders Graph, each in a process of its own (an assertion ends one only). Encodes; does the work only with "run" as second word, on numbers that are the same every time, and prints a summary of the answer.
// usage: mps-ops <number>; without a number: how many there are
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
typedef MPSGraphTensor *T;
int main(int argc, char **argv) { @autoreleasepool {
	const int count = 52;
	if (argc < 2) { printf("%d\n", count); return 0; }
	alarm(40);
	const int full = atoi(argv[1]), n = full < 40 ? full % 20 : 20 + (full - 40) / 2;
	const MPSDataType t = (full < 40 ? full >= 20 : full & 1) ? MPSDataTypeFloat16 : MPSDataTypeFloat32;
	id<MTLDevice> d = MTLCreateSystemDefaultDevice();
	printf("driver %s, chip \"%s\"\n", object_getClassName(d), d.name.UTF8String);
	MPSGraph *g = [MPSGraph new];
	T x = [g placeholderWithShape:@[@1, @32, @32, @16] dataType:t name:@"x"], y = nil, m = [g reshapeTensor:x withShape:@[@1, @128, @128] name:nil];
	T one = [g constantWithScalar:0.7 dataType:t];
	const char *what = "?";
	switch (n) {
	case 0: what = "matrix product"; y = [g matrixMultiplicationWithPrimaryTensor:m secondaryTensor:m name:nil]; break;
	case 1: what = "matrix product, plus, gelu"; y = [g additionWithPrimaryTensor:[g matrixMultiplicationWithPrimaryTensor:m secondaryTensor:m name:nil] secondaryTensor:one name:nil]; y = [g multiplicationWithPrimaryTensor:y secondaryTensor:[g erfWithTensor:y name:nil] name:nil]; break;
	case 2: what = "softmax"; y = [g softMaxWithTensor:m axis:2 name:nil]; break;
	case 3: what = "pooling"; y = [g maxPooling2DWithSourceTensor:x descriptor:[MPSGraphPooling2DOpDescriptor descriptorWithKernelWidth:2 kernelHeight:2 strideInX:2 strideInY:2 paddingStyle:MPSGraphPaddingStyleTF_VALID dataLayout:MPSGraphTensorNamedDataLayoutNHWC] name:nil]; break;
	case 4: what = "average pooling"; y = [g avgPooling2DWithSourceTensor:x descriptor:[MPSGraphPooling2DOpDescriptor descriptorWithKernelWidth:3 kernelHeight:3 strideInX:1 strideInY:1 paddingStyle:MPSGraphPaddingStyleTF_SAME dataLayout:MPSGraphTensorNamedDataLayoutNHWC] name:nil]; break;
	case 5: what = "resize"; y = [g resizeTensor:x size:@[@64, @64] mode:MPSGraphResizeBilinear centerResult:YES alignCorners:NO layout:MPSGraphTensorNamedDataLayoutNHWC name:nil]; break;
	case 6: what = "transpose"; y = [g transposeTensor:x dimension:1 withDimension:3 name:nil]; break;
	case 7: what = "join"; y = [g concatTensors:@[x, x] dimension:3 name:nil]; break;
	case 8: what = "mean"; y = [g meanOfTensor:x axes:@[@1, @2] name:nil]; break;
	case 9: what = "sum"; y = [g reductionSumWithTensor:x axes:@[@3] name:nil]; break;
	case 10: what = "normalisation"; { T a = [g meanOfTensor:x axes:@[@1, @2] name:nil], v = [g varianceOfTensor:x axes:@[@1, @2] name:nil]; y = [g normalizationWithTensor:x meanTensor:a varianceTensor:v gammaTensor:nil betaTensor:nil epsilon:1e-3 name:nil]; } break;
	case 11: what = "transposed convolution"; { NSMutableData *w = [NSMutableData dataWithLength:3 * 3 * 16 * 16 * (t == MPSDataTypeFloat16 ? 2 : 4)]; if (t == MPSDataTypeFloat16) for (int i = 0; i < 2304; i++) ((__fp16 *)w.mutableBytes)[i] = (i % 7) * 0.01f; else for (int i = 0; i < 2304; i++) ((float *)w.mutableBytes)[i] = (i % 7) * 0.01f;
		T f = [g constantWithData:w shape:@[@3, @3, @16, @16] dataType:t];
		y = [g convolutionTranspose2DWithSourceTensor:x weightsTensor:f outputShape:@[@1, @64, @64, @16] descriptor:[MPSGraphConvolution2DOpDescriptor descriptorWithStrideInX:2 strideInY:2 dilationRateInX:1 dilationRateInY:1 groups:1 paddingStyle:MPSGraphPaddingStyleTF_SAME dataLayout:MPSGraphTensorNamedDataLayoutNHWC weightsLayout:MPSGraphTensorNamedDataLayoutHWIO] name:nil]; } break;
	case 12: what = "slice and pad"; y = [g padTensor:[g sliceTensor:x dimension:1 start:4 length:16 name:nil] withPaddingMode:MPSGraphPaddingModeReflect leftPadding:@[@0, @2, @2, @0] rightPadding:@[@0, @2, @2, @0] constantValue:0 name:nil]; break;
	case 13: what = "gather"; { int32_t at[4] = {1, 5, 9, 2}; T i = [g constantWithData:[NSData dataWithBytes:at length:16] shape:@[@4] dataType:MPSDataTypeInt32]; y = [g gatherWithUpdatesTensor:x indicesTensor:i axis:1 batchDimensions:0 name:nil]; } break;
	case 14: what = "largest four"; y = [g topKWithSourceTensor:m k:4 name:nil][0]; break;
	case 15: what = "place of the largest"; y = [g reductionArgMaximumWithTensor:m axis:2 name:nil]; break;
	case 16: what = "long chain"; y = x; for (int i = 0; i < 6; i++) y = [g tanhWithTensor:[g additionWithPrimaryTensor:[g multiplicationWithPrimaryTensor:y secondaryTensor:one name:nil] secondaryTensor:x name:nil] name:nil]; break;
	case 17: what = "attention"; y = [g matrixMultiplicationWithPrimaryTensor:[g softMaxWithTensor:[g multiplicationWithPrimaryTensor:[g matrixMultiplicationWithPrimaryTensor:m secondaryTensor:[g transposeTensor:m dimension:1 withDimension:2 name:nil] name:nil] secondaryTensor:one name:nil] axis:2 name:nil] secondaryTensor:m name:nil]; break;
	case 18: what = "compare and choose"; y = [g selectWithPredicateTensor:[g greaterThanWithPrimaryTensor:x secondaryTensor:one name:nil] truePredicateTensor:x falsePredicateTensor:[g negativeWithTensor:x name:nil] name:nil]; break;
	case 20: what = "vector times matrix"; y = [g matrixMultiplicationWithPrimaryTensor:[g sliceTensor:m dimension:1 start:3 length:1 name:nil] secondaryTensor:m name:nil]; break;
	case 21: what = "matrix times vector"; y = [g matrixMultiplicationWithPrimaryTensor:m secondaryTensor:[g sliceTensor:m dimension:2 start:3 length:1 name:nil] name:nil]; break;
	case 22: what = "vector times turned matrix"; y = [g matrixMultiplicationWithPrimaryTensor:[g sliceTensor:m dimension:1 start:3 length:1 name:nil] secondaryTensor:[g transposeTensor:m dimension:1 withDimension:2 name:nil] name:nil]; break;
	case 23: case 24: { const BOOL four = n == 24; what = four ? "vector times 4-bit matrix" : "vector times 8-bit matrix";
		NSMutableData *w = [NSMutableData dataWithLength:128 * 128 / (four ? 2 : 1)]; for (NSUInteger i = 0; i < w.length; i++) ((uint8_t *)w.mutableBytes)[i] = (uint8_t)((i * 2654435761u) >> 23);
		T q = [g constantWithData:w shape:@[@128, @128] dataType:four ? MPSDataTypeInt4 : MPSDataTypeInt8];
		q = [g dequantizeTensor:q scale:0.01 zeroPoint:0 dataType:t name:nil];
		y = [g matrixMultiplicationWithPrimaryTensor:[g sliceTensor:m dimension:1 start:3 length:1 name:nil] secondaryTensor:q name:nil]; break; }
	case 25: what = "vector times matrix, batches"; { T b = [g reshapeTensor:x withShape:@[@4, @64, @64] name:nil]; y = [g matrixMultiplicationWithPrimaryTensor:[g sliceTensor:b dimension:1 start:3 length:1 name:nil] secondaryTensor:b name:nil]; } break;
	case 19: what = "convert"; y = [g castTensor:[g castTensor:x toType:MPSDataTypeInt32 name:@"i"] toType:t name:@"f"]; break;
	}
	printf("ops: %2d %s %s: ", full, t == MPSDataTypeFloat16 ? "half" : "float", what); fflush(stdout);
	id<MTLBuffer> b = [d newBufferWithLength:32 * 32 * 16 * 4 options:MTLResourceStorageModeShared];
	for (uint32_t i = 0; i < 16384; i++) { const float v = ((i * 2654435761u) >> 22) / 512.0f - 0.7f; if (t == MPSDataTypeFloat16) ((__fp16 *)b.contents)[i] = v; else ((float *)b.contents)[i] = v; }
	MPSCommandBuffer *cb = [MPSCommandBuffer commandBufferFromCommandQueue:[d newCommandQueue]];
	MPSGraphTensorData *feed = [[MPSGraphTensorData alloc] initWithMTLBuffer:b shape:@[@1, @32, @32, @16] dataType:t];
	NSDictionary *r = [g encodeToCommandBuffer:cb feeds:@{x: feed} targetTensors:@[y] targetOperations:nil executionDescriptor:nil];
	if (argc > 2) { [cb commit]; [cb waitUntilCompleted];
		if (cb.status != MTLCommandBufferStatusCompleted) { printf("FAILED\n"); return 1; }
		MPSNDArray *a = [r[y] mpsndarray]; size_t many = 1; for (NSUInteger i = 0; i < a.numberOfDimensions; i++) many *= [a lengthOfDimension:i];
		void *o = calloc(many, 8); [a readBytes:o strideBytes:nil]; double sum = 0, size = 0, mix = 0;
		for (size_t i = 0; i < many; i++) { const double v = a.dataType == MPSDataTypeFloat16 ? ((__fp16 *)o)[i] : a.dataType == MPSDataTypeInt32 ? ((int *)o)[i] : ((float *)o)[i]; sum += v; size += fabs(v); mix += v * (1 + i % 13); }
		printf("answer %zu %.6g %.6g %.6g\n", many, sum, size, mix); return 0; }
	printf("encoded\n");
	return 0;
} }

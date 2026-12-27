// Processor time for one picture of a desktop-like layer tree, drawn by Core Animation into a texture nobody sees (no window).   ca-cost [pictures [FILE]]   FILE: every 10th picture is written there, to compare two translators; the time means nothing then.
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreGraphics/CoreGraphics.h>
#import <sys/resource.h>
#import <time.h>
static double mine(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int order(const void *a, const void *b) { return *(double *)a < *(double *)b ? -1 : 1; }
static double cpu(void) { struct rusage r; getrusage(RUSAGE_SELF, &r); return r.ru_utime.tv_sec + r.ru_stime.tv_sec + (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1e6; }
int main(int c, char **v) { @autoreleasepool {
	const int n = c > 1 ? atoi(v[1]) : 300, W = 2400, H = 1600;
	id<MTLDevice> d = MTLCreateSystemDefaultDevice(); id<MTLCommandQueue> q = [d newCommandQueue];
	MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:W height:H mipmapped:NO];
	t.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead; t.storageMode = MTLStorageModePrivate;
	id<MTLTexture> to[2] = {[d newTextureWithDescriptor:t], [d newTextureWithDescriptor:t]};
	CARenderer *r = [CARenderer rendererWithMTLTexture:to[0] options:@{kCARendererMetalCommandQueue: q}];
	CGColorSpaceRef s = CGColorSpaceCreateDeviceRGB(); CALayer *root = [CALayer layer]; root.frame = r.bounds = CGRectMake(0, 0, W, H);
	CGColorRef back = CGColorCreate(s, (CGFloat[]){0.1, 0.2, 0.3, 1}); root.backgroundColor = back; NSMutableArray<CALayer *> *w = [NSMutableArray array];
	for (int i = 0; i < 8; i++) { CALayer *l = [CALayer layer]; l.frame = CGRectMake(100 + i * 180, 100 + i * 90, 700, 500); l.cornerRadius = 20; l.masksToBounds = YES; l.opacity = 0.9;
		CALayer *shadow = [CALayer layer]; shadow.frame = l.frame; shadow.backgroundColor = back; shadow.cornerRadius = 20; shadow.shadowOpacity = 0.5; shadow.shadowRadius = 30; [root addSublayer:shadow];
		for (int k = 0; k < 12; k++) { CALayer *m = [CALayer layer]; m.frame = CGRectMake(10 + k * 50, 20 + k * 30, 200, 60); m.cornerRadius = 8; CGColorRef x = CGColorCreate(s, (CGFloat[]){k / 12.0, i / 8.0, 0.5, 0.8}); m.backgroundColor = x; m.borderWidth = 1; [l addSublayer:m]; CGColorRelease(x); }
		[root addSublayer:l]; [w addObject:shadow]; [w addObject:l]; }
#ifdef GLASS          // panels of glass and layers that mix with the picture under them, as the desktop has them: their shaders read what they draw over
	Class filter = NSClassFromString(@"CAFilter"), backdrop = NSClassFromString(@"CABackdropLayer"); SEL make = NSSelectorFromString(@"filterWithType:");
	id (^kind)(NSString *) = ^id(NSString *name) { return ((id (*)(id, SEL, id))[filter methodForSelector:make])(filter, make, name); };
	NSArray *mix = @[@"multiplyBlendMode", @"screenBlendMode", @"overlayBlendMode", @"softLightBlendMode", @"plusD", @"plusL", @"darkenBlendMode", @"colorDodgeBlendMode"];
	for (int i = 0; i < 6; i++) { CALayer *g = [backdrop layer]; g.frame = CGRectMake(60 + i * 380, 200 + i * 60, 340, 420); g.cornerRadius = 24; g.masksToBounds = YES;
		id blur = kind(@"gaussianBlur"); [blur setValue:@20 forKey:@"inputRadius"]; g.filters = @[blur]; [root addSublayer:g]; [w addObject:g];
		for (int k = 0; k < 8; k++) { CALayer *m = [CALayer layer]; m.frame = CGRectMake(20 + (k % 2) * 160, 20 + k * 48, 150, 40); m.cornerRadius = 6;
			CGColorRef x = CGColorCreate(s, (CGFloat[]){0.3 + k / 12.0, 0.6, 0.9 - k / 10.0, 0.7}); m.backgroundColor = x; m.compositingFilter = kind(mix[k]); [g addSublayer:m]; } }
#endif
	r.layer = root; double a = 0, at = 0, own = 0, *took = calloc(n + 1, sizeof(double));
	FILE *keep = c > 2 ? fopen(v[2], "wb") : NULL; id<MTLBuffer> copy = keep ? [d newBufferWithLength:W * H * 4 options:MTLResourceStorageModeShared] : nil;
	for (int i = -30; i < n; i++) { @autoreleasepool {
		if (i == 0) { a = cpu(); at = CACurrentMediaTime(); }
		[CATransaction begin]; [CATransaction setDisableActions:YES];
		for (CALayer *l in w) l.position = CGPointMake(500 + 200 * cos(i * 0.05) + 100, 500 + 150 * sin(i * 0.05)); [CATransaction commit]; [CATransaction flush];
		const double m0 = mine(), w0 = CACurrentMediaTime();
		[r setDestination:to[i & 1]]; [r beginFrameAtTime:CACurrentMediaTime() timeStamp:NULL]; [r addUpdateRect:root.bounds]; [r render]; [r endFrame]; if (i >= 0) { own += mine() - m0; took[i] = CACurrentMediaTime() - w0; }
		if (keep && i >= 0 && i % 10 == 0) { id<MTLCommandBuffer> b = [q commandBuffer]; id<MTLBlitCommandEncoder> e = [b blitCommandEncoder];
			[e copyFromTexture:to[i & 1] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(W, H, 1) toBuffer:copy destinationOffset:0 destinationBytesPerRow:W * 4 destinationBytesPerImage:W * H * 4];
			[e endEncoding]; [b commit]; [b waitUntilCompleted]; if (b.error) printf("picture %d failed: %s\n", i, b.error.localizedDescription.UTF8String); fwrite(copy.contents, 1, W * H * 4, keep); }
		usleep(4000); } }
	if (keep) fclose(keep);
	qsort(took, n, sizeof(double), order);
	printf("%.2f ms of processor time a picture, %.1f ms from one to the next; main thread: works %.2f ms, busy for %.2f ms (middle), %.2f ms (95 of 100); %s\n", (cpu() - a) / n * 1e3, (CACurrentMediaTime() - at) / n * 1e3, own / n * 1e3, took[n / 2] * 1e3, took[n * 95 / 100] * 1e3, d.name.UTF8String);
} return 0; }

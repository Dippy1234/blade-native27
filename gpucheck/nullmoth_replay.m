// What Apple's machine learning asks of Metal, given a second time to NullMoth's driver without a chip: every shader it links is translated and reported.
// The program itself runs on the Intel chip and only encodes. Compiled together with mps_conv.m or mps_ops.m (their main renamed). usage: NVMTL_ICD_LIB=/nowhere nullmoth-replay <.../MacOS/BladeMetal>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <dlfcn.h>
int replay_main(int, char **);
static id<MTLDevice> bare; static int good, bad; static char kMade;
static NSMutableDictionary *libs, *seen;
static id<MTLLibrary> twin(id<MTLLibrary> l) {           // the same library on the bare device
	NSString *path = objc_getAssociatedObject(l, &kMade); if (path && ![path isKindOfClass:NSString.class]) { id t = ((id (^)(void))path)(); objc_setAssociatedObject(l, &kMade, nil, OBJC_ASSOCIATION_RETAIN); NSString *key = [NSString stringWithFormat:@"joined %p", l]; libs[key] = t ?: NSNull.null; objc_setAssociatedObject(l, &kMade, key, OBJC_ASSOCIATION_RETAIN); return t; }
	if (!path) { printf("replay: a library of %s was opened in an unknown way\n", l.label.UTF8String ?: "no name"); return nil; }
	if (!libs[path]) { NSError *e = nil; id t = [bare newLibraryWithURL:[NSURL fileURLWithPath:path] error:&e]; if (!t) printf("replay: %s: %s\n", path.UTF8String, e.localizedDescription.UTF8String); libs[path] = t ?: NSNull.null; }
	return libs[path] == NSNull.null ? nil : libs[path];
}
static void swap(Class c, SEL s, id block, IMP *old) { Method m = class_getInstanceMethod(c, s); if (!m) { printf("replay: no %s in %s\n", sel_getName(s), class_getName(c)); return; } *old = method_getImplementation(m); class_addMethod(c, s, *old, method_getTypeEncoding(m)); method_setImplementation(class_getInstanceMethod(c, s), imp_implementationWithBlock(block)); }
typedef id (^Again)(void);
static id again(id f) { Again a = f ? objc_getAssociatedObject(f, &kMade) : nil; if (f && !a) printf("replay: %s was made in an unknown way\n", [f name].UTF8String); return a ? a() : nil; }
static void replay(MTLComputePipelineDescriptor *p) {
	id<MTLFunction> f = again(p.computeFunction); NSString *name = p.computeFunction.name;
	if (!f) { printf("replay: %s: could not be asked for again\n", name.UTF8String); return; }
	MTLComputePipelineDescriptor *n = [MTLComputePipelineDescriptor new]; n.computeFunction = f; int links = 0;
	if (p.linkedFunctions) { MTLLinkedFunctions *l = [MTLLinkedFunctions linkedFunctions];
		id (^all)(NSArray *) = ^id(NSArray *a) { NSMutableArray *o = [NSMutableArray array]; for (id x in a) { id y = again(x); if (y) [o addObject:y]; else printf("replay: %s: a linked function is missing\n", name.UTF8String); } return a ? o : nil; };
		l.functions = all(p.linkedFunctions.functions); l.privateFunctions = all(p.linkedFunctions.privateFunctions); l.binaryFunctions = all(p.linkedFunctions.binaryFunctions);
		NSMutableDictionary *g = [NSMutableDictionary dictionary]; for (NSString *k in p.linkedFunctions.groups) g[k] = all(p.linkedFunctions.groups[k]); if (g.count) l.groups = g; links = (int)(l.functions.count + l.privateFunctions.count); n.linkedFunctions = l; }
	NSError *e = nil; const CFAbsoluteTime t = CFAbsoluteTimeGetCurrent(); id s = [bare newComputePipelineStateWithDescriptor:n options:0 reflection:nil error:&e];
	NSString *why = e.localizedDescription ?: @"";
	const BOOL refused = [why containsString:@"translate"] || [why containsString:@"link"]; refused ? bad++ : good++;      // anything else is the missing chip
	printf("replay: %s (%d linked) %.1f s: %s\n", name.UTF8String, links, CFAbsoluteTimeGetCurrent() - t, refused ? why.UTF8String : s ? "made" : [@"translated; without a chip: " stringByAppendingString:why].UTF8String); fflush(stdout);
}
int main(int argc, char **argv) { @autoreleasepool {
	if (!getenv("NVMTL_ICD_LIB") || strcmp(getenv("NVMTL_ICD_LIB"), "/nowhere") || argc < 2) { puts("replay: set NVMTL_ICD_LIB=/nowhere"); return 2; }
	setvbuf(stdout, NULL, _IOLBF, 0); libs = [NSMutableDictionary dictionary]; seen = [NSMutableDictionary dictionary];
	id<MTLDevice> d = MTLCreateSystemDefaultDevice(); if ([d.name containsString:@"NVIDIA"]) { puts("replay: this must run on the Intel chip"); return 2; }
	if (!dlopen(argv[1], RTLD_NOW | RTLD_LOCAL)) { puts(dlerror()); return 1; } bare = [[objc_getClass("NVMTLDevice") alloc] init];
	id<MTLLibrary> any = [d newLibraryWithSource:@"kernel void k() {}" options:nil error:nil]; Class L = object_getClass(any), D = object_getClass(d);
	static IMP u, u2, u3, u4, u5, u6, a, b, c, p1, p2, p3;
	swap(D, @selector(newLibraryWithURL:error:), ^id(id me, NSURL *url, NSError **e) { id l = ((id (*)(id, SEL, id, NSError **))u)(me, @selector(newLibraryWithURL:error:), url, e); if (l) objc_setAssociatedObject(l, &kMade, url.path, OBJC_ASSOCIATION_RETAIN); return l; }, &u);
	swap(D, sel_registerName("newLibraryWithFile:error:"), ^id(id me, NSString *file, NSError **e) { id l = ((id (*)(id, SEL, id, NSError **))u2)(me, sel_registerName("newLibraryWithFile:error:"), file, e); if (l) objc_setAssociatedObject(l, &kMade, file, OBJC_ASSOCIATION_RETAIN); return l; }, &u2);
	swap(D, @selector(newLibraryWithData:error:), ^id(id me, dispatch_data_t x, NSError **e) { id l = ((id (*)(id, SEL, id, NSError **))u3)(me, @selector(newLibraryWithData:error:), x, e); if (l) { NSString *f = [NSTemporaryDirectory() stringByAppendingFormat:@"replay-%lu.metallib", (unsigned long)dispatch_data_get_size(x)]; [(NSData *)x writeToFile:f atomically:YES]; objc_setAssociatedObject(l, &kMade, f, OBJC_ASSOCIATION_RETAIN); } return l; }, &u3);
	NSArray *(^twins)(NSArray *) = ^(NSArray *f) { NSMutableArray *o = [NSMutableArray array]; for (id x in f) { id y = again(x); if (y) [o addObject:y]; else printf("replay: a function to join is missing\n"); } return o; };
	id (^joined)(id, id (^)(NSError **)) = ^id(id l, id (^make)(NSError **)) { if (l) objc_setAssociatedObject(l, &kMade, ^id { NSError *e = nil; id t = make(&e); if (!t) printf("replay: joined functions refused: %s\n", e.localizedDescription.UTF8String); return t; }, OBJC_ASSOCIATION_COPY); return l; };
	SEL dag = sel_registerName("newLibraryWithDAG:functions:error:");
	swap(D, dag, ^id(id me, NSString *g, NSArray *f, NSError **e) { id l = ((id (*)(id, SEL, id, id, NSError **))u4)(me, dag, g, f, e); return joined(l, ^id(NSError **x) { return ((id (*)(id, SEL, id, id, NSError **))objc_msgSend)(bare, dag, g, twins(f), x); }); }, &u4);
	for (int spi = 0; spi < 2; spi++) { SEL st = sel_registerName(spi ? "newLibraryWithStitchedDescriptorSPI:error:" : "newLibraryWithStitchedDescriptor:error:"); IMP *old = spi ? &u6 : &u5;
		swap(D, st, ^id(id me, MTLStitchedLibraryDescriptor *q, NSError **e) { id l = ((id (*)(id, SEL, id, NSError **))*old)(me, st, q, e); MTLStitchedLibraryDescriptor *w = [q copy]; return joined(l, ^id(NSError **x) { w.functions = twins(w.functions); return ((id (*)(id, SEL, id, NSError **))objc_msgSend)(bare, st, w, x); }); }, old); }
	void (^keep)(id, Again) = ^(id f, Again g) { if (f) objc_setAssociatedObject(f, &kMade, g, OBJC_ASSOCIATION_COPY); };
	swap(L, @selector(newFunctionWithName:), ^id(id<MTLLibrary> me, NSString *n) { id f = ((id (*)(id, SEL, id))a)(me, @selector(newFunctionWithName:), n); keep(f, ^{ return [twin(me) newFunctionWithName:n]; }); return f; }, &a);
	swap(L, @selector(newFunctionWithName:constantValues:error:), ^id(id<MTLLibrary> me, NSString *n, MTLFunctionConstantValues *v, NSError **e) { id f = ((id (*)(id, SEL, id, id, NSError **))b)(me, @selector(newFunctionWithName:constantValues:error:), n, v, e); MTLFunctionConstantValues *w = [v copy]; keep(f, ^{ return [twin(me) newFunctionWithName:n constantValues:w error:nil]; }); return f; }, &b);
	swap(L, @selector(newFunctionWithDescriptor:error:), ^id(id<MTLLibrary> me, MTLFunctionDescriptor *q, NSError **e) { id f = ((id (*)(id, SEL, id, NSError **))c)(me, @selector(newFunctionWithDescriptor:error:), q, e); MTLFunctionDescriptor *r = [q copy]; keep(f, ^{ return [twin(me) newFunctionWithDescriptor:r error:nil]; }); return f; }, &c);
	swap(D, @selector(newComputePipelineStateWithDescriptor:options:reflection:error:), ^id(id me, MTLComputePipelineDescriptor *q, NSUInteger o, void *r, NSError **e) { replay(q); return ((id (*)(id, SEL, id, NSUInteger, void *, NSError **))p1)(me, @selector(newComputePipelineStateWithDescriptor:options:reflection:error:), q, o, r, e); }, &p1);
	swap(D, @selector(newComputePipelineStateWithFunction:error:), ^id(id me, id f, NSError **e) { MTLComputePipelineDescriptor *q = [MTLComputePipelineDescriptor new]; q.computeFunction = f; replay(q); return ((id (*)(id, SEL, id, NSError **))p2)(me, @selector(newComputePipelineStateWithFunction:error:), f, e); }, &p2);
	char *av[] = {argv[0], argc > 2 ? argv[2] : NULL, NULL}; const int r = replay_main(argc > 2 ? 2 : 1, av);
	printf("replay: RESULT %d translated, %d refused (program: %d)\n", good, bad, r); fflush(stdout); _exit(bad != 0);
} }

// NullMoth's driver without a chip: its device made bare, shaders built and translated. Run with NVMTL_ICD_LIB=/nowhere so that no Vulkan driver opens.
// usage: nullmoth-dry <.../MacOS/BladeMetal>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#include <dlfcn.h>
static NSString *const T = @"#include <metal_stdlib>\nusing namespace metal;\nstruct V { float4 p [[position]]; };\nvertex V v(uint i [[vertex_id]]) { V o; o.p = float4(i, 0, 0, 1); return o; }\nfragment float4 f(V i [[stage_in]]) { return i.p; }\nkernel void k(device uint *a [[buffer(0)]], uint i [[thread_position_in_grid]]) { a[i] = i; }\nconstant uint n [[function_constant(0)]];\nkernel void c(device uint *a [[buffer(0)]], uint i [[thread_position_in_grid]]) { a[i] = n; }\n[[visible]] float one(float x) { return x + 1; }\nkernel void t(visible_function_table<float(float)> t [[buffer(0)]], device float *o [[buffer(1)]], uint i [[thread_position_in_grid]]) { o[i] = t[i](1); }";
int main(int c, char **v) { @autoreleasepool {
	alarm(40);
	if (!getenv("NVMTL_ICD_LIB") || strcmp(getenv("NVMTL_ICD_LIB"), "/nowhere")) { puts("dry: set NVMTL_ICD_LIB=/nowhere"); return 2; }
	if (!dlopen(v[1], RTLD_NOW)) { puts(dlerror()); return 1; }
	id d = [[objc_getClass("XnuCpuMetalDevice") alloc] init]; NSError *e = nil;
	void *g = dlsym(RTLD_DEFAULT, "gNVMTLMainDevice"); printf("dry: device %s, main device symbol %s\n", object_getClassName(d), g ? "there" : "hidden");
	id<MTLLibrary> l = [(id<MTLDevice>)d newLibraryWithSource:T options:nil error:&e]; printf("dry: library %s %s\n", l ? object_getClassName(l) : "none", e.localizedDescription.UTF8String ?: "");
	int bad = !l; for (NSString *s in @[@"v", @"f", @"k", @"one", @"t"]) { id<MTLFunction> fn = [l newFunctionWithName:s]; printf("dry: %s %s\n", s.UTF8String, fn ? "made" : "NONE"); bad += !fn; }
	uint32_t n = 7; MTLFunctionConstantValues *cv = [MTLFunctionConstantValues new]; [cv setConstantValue:&n type:MTLDataTypeUInt atIndex:0]; id fn = [l newFunctionWithName:@"c" constantValues:cv error:&e]; printf("dry: c with a constant %s\n", fn ? "made" : e.localizedDescription.UTF8String); bad += !fn;
	printf("dry: %s\n", bad ? "SOMETHING FAILED" : "all made"); fflush(stdout); _exit(bad != 0);
} }

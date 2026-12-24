// A shader file of Apple's read by NullMoth's driver without a chip. usage: NVMTL_ICD_LIB=/nowhere nullmoth-lib <.../MacOS/BladeMetal> <file.metallib> ...
#import <Metal/Metal.h>
#import <objc/runtime.h>
#include <dlfcn.h>
int main(int c, char **v) { @autoreleasepool {
	alarm(55); if (!getenv("NVMTL_ICD_LIB") || strcmp(getenv("NVMTL_ICD_LIB"), "/nowhere") || !dlopen(v[1], RTLD_NOW)) return 2;
	id<MTLDevice> d = [[objc_getClass("NVMTLDevice") alloc] init];
	for (int i = 2; i < c; i++) { NSError *e = nil; const CFAbsoluteTime t = CFAbsoluteTimeGetCurrent(); id<MTLLibrary> l = [d newLibraryWithURL:[NSURL fileURLWithPath:@(v[i])] error:&e]; printf("lib: %s: %lu functions, %.1f s %s\n", v[i], (unsigned long)l.functionNames.count, CFAbsoluteTimeGetCurrent() - t, e.localizedDescription.UTF8String ?: ""); fflush(stdout); }
	_exit(0);
} }

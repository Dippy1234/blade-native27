// Opens the plug-in as IOKit does: by its folder and its kind.   keyboard_plugin FOLDER
#import <Foundation/Foundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
int main(int n, char **v) { @autoreleasepool {
	CFPlugInRef p = CFPlugInCreate(NULL, (__bridge CFURLRef)[NSURL fileURLWithPath:@(v[1])]);
	CFUUIDRef type = CFUUIDCreateFromString(NULL, CFSTR("6B0340D3-5798-4064-AA17-9204C7B06FFD"));
	NSArray *f = p ? CFBridgingRelease(CFPlugInFindFactoriesForPlugInTypeInPlugIn(type, p)) : nil;
	void *one = f.count ? CFPlugInInstanceCreate(NULL, (__bridge CFUUIDRef)f[0], type) : NULL;
	printf("factories %lu, instance %s\n", (unsigned long)f.count, one ? "made" : "NONE"); return !one;
} }

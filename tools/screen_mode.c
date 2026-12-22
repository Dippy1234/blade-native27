#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>
int main(void){CGDirectDisplayID d=CGMainDisplayID();CGDisplayModeRef c=CGDisplayCopyDisplayMode(d);
printf("now %zux%zu points, %zux%zu pixels, %.1f Hz\n",CGDisplayModeGetWidth(c),CGDisplayModeGetHeight(c),CGDisplayModeGetPixelWidth(c),CGDisplayModeGetPixelHeight(c),CGDisplayModeGetRefreshRate(c));
const void*k[]={kCGDisplayShowDuplicateLowResolutionModes},*v[]={kCFBooleanTrue};CFDictionaryRef o=CFDictionaryCreate(0,k,v,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
CFArrayRef a=CGDisplayCopyAllDisplayModes(d,o);for(int i=0;i<CFArrayGetCount(a);i++){CGDisplayModeRef m=(void*)CFArrayGetValueAtIndex(a,i);printf(" %zux%zu/%zux%zu",CGDisplayModeGetWidth(m),CGDisplayModeGetHeight(m),CGDisplayModeGetPixelWidth(m),CGDisplayModeGetPixelHeight(m));}puts("");}

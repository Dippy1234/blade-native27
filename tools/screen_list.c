#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
CFUUIDRef CGDisplayCreateUUIDFromDisplayID(CGDirectDisplayID);
int main(void){CGDirectDisplayID d[16];uint32_t n=0;CGGetOnlineDisplayList(16,d,&n);for(uint32_t i=0;i<n;i++){CGRect r=CGDisplayBounds(d[i]);CFUUIDRef u=CGDisplayCreateUUIDFromDisplayID(d[i]);char b[64]="none";if(u)CFStringGetCString(CFUUIDCreateString(0,u),b,64,kCFStringEncodingUTF8);printf("builtin %d main %d turn %.0f at %.0f,%.0f %.0fx%.0f allF %d\n",CGDisplayIsBuiltin(d[i]),CGDisplayIsMain(d[i]),CGDisplayRotation(d[i]),r.origin.x,r.origin.y,r.size.width,r.size.height,!strcmp(b,"FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF"));}}

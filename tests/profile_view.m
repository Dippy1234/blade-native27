// What macOS makes of a colour profile: its name, whether it verifies, and sRGB green in it.
#import <AppKit/AppKit.h>
int main(int c,char **v){(void)c;@autoreleasepool{
	NSData *d=[NSData dataWithContentsOfFile:@(v[1])];CFErrorRef e=NULL,w=NULL;
	ColorSyncProfileRef p=ColorSyncProfileCreate((__bridge CFDataRef)d,&e);
	NSColorSpace *s=[[NSColorSpace alloc] initWithICCProfileData:d];
	bool good=p&&ColorSyncProfileVerify(p,&e,&w);
	NSColor *g=[[NSColor colorWithSRGBRed:0 green:.5 blue:0 alpha:1] colorUsingColorSpace:s];
	CGFloat q[8]={0};if(g)[g getComponents:q];
	printf("%s|%d|%s|%.2f %.2f %.2f\n",s.localizedName.UTF8String,good,w?"warned":"clean",q[0],q[1],q[2]);}}

// Public macOS functions with structures by value, packed stack arguments or short results, which no program of Apple's uses and the translator therefore
// did not know (27 Dec 2026, tools/c_tables.py). Built for Intel and for ARM it has to print the same.
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#import <CoreMedia/CoreMedia.h>
#import <SceneKit/SceneKit.h>
#import <GLKit/GLKit.h>
#import <Vision/Vision.h>
#import <Accelerate/Accelerate.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl3.h>
#import <mach/mach.h>
#include <dlfcn.h>
static void m4(const char*n,SCNMatrix4 m){printf("%s",n);for(int i=0;i<16;i++)printf(" %.3f",((CGFloat*)&m)[i]);puts("");}
static void rect(const char*n,CGRect r){printf("%s %.3f %.3f %.3f %.3f\n",n,r.origin.x,r.origin.y,r.size.width,r.size.height);}
static void tm(const char*n,CMTime t){printf("%s %lld/%d %u %lld\n",n,t.value,t.timescale,t.flags,t.epoch);}
static void gl(void){
  CGLPixelFormatAttribute a[]={kCGLPFAOpenGLProfile,(CGLPixelFormatAttribute)kCGLOGLPVersion_3_2_Core,kCGLPFAColorSize,24,0};CGLPixelFormatObj p=0;GLint n;CGLContextObj c=0;
  if(CGLChoosePixelFormat(a,&p,&n)||!p||CGLCreateContext(p,0,&c)){puts("gl: no context");return;}
  CGLSetCurrentContext(c);GLuint t[2],f[2],v;glGenTextures(2,t);glGenFramebuffers(2,f);unsigned char px[4*8*8],out[4];
  for(int i=0;i<64;i++){px[4*i]=i;px[4*i+1]=2*i;px[4*i+2]=3*i;px[4*i+3]=255;}
  for(int k=0;k<2;k++){glBindTexture(GL_TEXTURE_2D,t[k]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,k?0:px);glBindFramebuffer(GL_FRAMEBUFFER,f[k]);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t[k],0);}
  glBindFramebuffer(GL_READ_FRAMEBUFFER,f[0]);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,f[1]);
  glBlitFramebuffer(0,0,8,8,0,8,8,0,GL_COLOR_BUFFER_BIT,GL_NEAREST);printf("glBlitFramebuffer error %x",glGetError());
  glBindFramebuffer(GL_READ_FRAMEBUFFER,f[1]);glReadPixels(3,1,1,1,GL_RGBA,GL_UNSIGNED_BYTE,out);printf(" pixel %d %d %d\n",out[0],out[1],out[2]);
  void(*blit)(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum)=dlsym(RTLD_DEFAULT,"glBlitFramebuffer");      // the way games fetch them
  glBindFramebuffer(GL_READ_FRAMEBUFFER,f[0]);blit(0,0,4,4,0,0,8,8,GL_COLOR_BUFFER_BIT,GL_LINEAR);printf("by dlsym error %x\n",glGetError());
  glGenTextures(1,&v);glBindTexture(GL_TEXTURE_3D,v);glTexImage3D(GL_TEXTURE_3D,0,GL_RGBA8,4,4,4,0,GL_RGBA,GL_UNSIGNED_BYTE,0);
  glTexSubImage3D(GL_TEXTURE_3D,0,1,1,1,2,2,2,GL_RGBA,GL_UNSIGNED_BYTE,px);unsigned char q[256]={0};glGetTexImage(GL_TEXTURE_3D,0,GL_RGBA,GL_UNSIGNED_BYTE,q);printf("glTexSubImage3D error %x pixel %d %d\n",glGetError(),q[4*(16+4+2)],q[4*(16+4+2)+1]);
  CGLSetCurrentContext(0);CGLDestroyContext(c);}
int main(int c,char**v){@autoreleasepool{setvbuf(stdout,0,_IONBF,0);
  SCNMatrix4 A=SCNMatrix4MakeRotation(0.5,1,2,3),B=SCNMatrix4MakeTranslation(4,5,6);m4("SCNMatrix4Mult",SCNMatrix4Mult(A,B));m4("SCNMatrix4Invert",SCNMatrix4Invert(SCNMatrix4Mult(A,B)));m4("SCNMatrix4Scale",SCNMatrix4Scale(A,2,3,4));m4("SCNMatrix4Rotate",SCNMatrix4Rotate(B,1,0,1,0));
  printf("SCNMatrix4EqualToMatrix4 %d %d identity %d\n",SCNMatrix4EqualToMatrix4(A,A),SCNMatrix4EqualToMatrix4(A,B),SCNMatrix4IsIdentity(SCNMatrix4Identity));
  printf("SCNVector4EqualToVector4 %d %d\n",SCNVector4EqualToVector4(SCNVector4Make(1,2,3,4),SCNVector4Make(1,2,3,4)),SCNVector4EqualToVector4(SCNVector4Make(1,2,3,4),SCNVector4Make(1,2,3,5)));
  CMTime a=CMTimeMakeWithEpoch(100,30,7);tm("CMTimeMakeWithEpoch",a);CMTimeRange r=CMTimeRangeMake(CMTimeMake(1,1),CMTimeMake(4,1)),s=CMTimeRangeMake(CMTimeMake(2,1),CMTimeMake(2,1));
  tm("CMTimeFoldIntoRange",CMTimeFoldIntoRange(CMTimeMake(23,2),r));tm("CMTimeMapDurationFromRangeToRange",CMTimeMapDurationFromRangeToRange(CMTimeMake(3,1),r,s));printf("CMTimeRangeContainsTimeRange %d %d\n",CMTimeRangeContainsTimeRange(r,s),CMTimeRangeContainsTimeRange(s,r));
  printf("CMTimeMapping %s\n",[(__bridge_transfer NSString*)CMTimeMappingCopyDescription(0,CMTimeMappingMake(r,s)) UTF8String]);
  CGAffineTransformComponents k={{2,3},0.1,0.4,{5,6}};CGAffineTransform t=CGAffineTransformMakeWithComponents(k);printf("CGAffineTransformMakeWithComponents %.3f %.3f %.3f %.3f %.3f %.3f\n",t.a,t.b,t.c,t.d,t.tx,t.ty);
  CGAffineTransform fm=CGAffineTransformMake(1,.1,.2,1,3,4);CTFontRef f=CTFontCreateWithName(CFSTR("Menlo"),20,&fm);t=CTFontGetMatrix(f);printf("CTFontGetMatrix %.3f %.3f %.3f %.3f\n",t.a,t.b,t.c,t.d);CGFontRef g=CTFontCopyGraphicsFont(f,0);rect("CGFontGetFontBBox",CGFontGetFontBBox(g));
  CGRect box=CGRectMake(10,20,300,400);NSMutableData*d=[NSMutableData data];CGDataConsumerRef dc=CGDataConsumerCreateWithCFData((__bridge CFMutableDataRef)d);CGContextRef pc=CGPDFContextCreate(dc,&box,0);CGPDFContextBeginPage(pc,0);CGPDFContextEndPage(pc);CGPDFContextClose(pc);CFRelease(pc);
  CGPDFDocumentRef doc=CGPDFDocumentCreateWithProvider(CGDataProviderCreateWithCFData((__bridge CFDataRef)d));CGRect(*mb)(CGPDFDocumentRef,int)=dlsym(RTLD_DEFAULT,"CGPDFDocumentGetMediaBox");rect("CGPDFDocumentGetMediaBox",mb(doc,1));
  CFGregorianDate gd={2026,12,27,17,30,12.5},ge={2026,13,27,17,30,12.5};printf("CFGregorianDateIsValid %d %d\n",CFGregorianDateIsValid(gd,kCFGregorianAllUnits),CFGregorianDateIsValid(ge,kCFGregorianAllUnits));
  CFGregorianUnits u=CFAbsoluteTimeGetDifferenceAsGregorianUnits(9e7,1e6,0,kCFGregorianAllUnits);printf("CFGregorianUnits %d %d %d %d %d %.1f\n",u.years,u.months,u.days,u.hours,u.minutes,u.seconds);
  rect("VNImageRectForNormalizedRect",VNImageRectForNormalizedRectUsingRegionOfInterest(CGRectMake(.1,.2,.3,.4),640,480,CGRectMake(.5,.5,.25,.25)));
  GLKMatrix4 G=GLKMatrix4MakeRotation(.7,1,1,0);bool ok=0;G=GLKMatrix4Invert(G,&ok);printf("GLKMatrix4Invert %d %.3f %.3f %.3f %s\n",ok,G.m[0],G.m[1],G.m[6],[NSStringFromGLKVector4(GLKVector4Make(1,2,3,4)) UTF8String]);
  unsigned char src[64],dst[64]={0};for(int i=0;i<64;i++)src[i]=i*3;vImage_Buffer In={src,8,8,8},O={dst,8,8,8};short kern[9]={1,2,1,2,4,2,1,2,1};long e=vImageConvolve_Planar8(&In,&O,0,0,0,kern,3,3,16,77,kvImageBackgroundColorFill);int sum=0;for(int i=0;i<64;i++)sum+=dst[i]*(i+1);printf("vImageConvolve_Planar8 %ld %d\n",e,sum);
  float fs[64],fd[64]={0},kx[3]={1,2,1},ky[3]={1,0,-1};for(int i=0;i<64;i++)fs[i]=i*i;vImage_Buffer FI={fs,8,8,32},FO={fd,8,8,32};e=vImageSepConvolve_PlanarF(&FI,&FO,0,0,0,kx,3,ky,3,.5,2.5,kvImageBackgroundColorFill);float q=0;for(int i=0;i<64;i++)q+=fd[i]*(i%7);printf("vImageSepConvolve_PlanarF %ld %.2f\n",e,q);
  unsigned char im[64];memset(im,200,64);CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceExtendedSRGB);CGImageRef i2=CGImageCreateWithContentHeadroom(2.5,4,4,8,32,16,cs,kCGImageAlphaPremultipliedLast,CGDataProviderCreateWithData(0,im,64,0),0,true,kCGRenderingIntentSaturation);
  printf("CGImageCreateWithContentHeadroom %d",i2!=0);if(i2)printf(" %zu %.2f interpolate %d intent %d",CGImageGetWidth(i2),CGImageGetContentHeadroom(i2),CGImageGetShouldInterpolate(i2),CGImageGetRenderingIntent(i2));puts("");
  UInt8 bits[2]={0x81,0x40};CFBitVectorRef bv=CFBitVectorCreate(0,bits,16);printf("CFBitVectorContainsBit %d %d\n",CFBitVectorContainsBit(bv,CFRangeMake(0,16),1),CFBitVectorContainsBit(bv,CFRangeMake(1,5),1));
  CGPathRef p1=CGPathCreateWithRect(CGRectMake(0,0,10,10),0),p2=CGPathCreateWithRect(CGRectMake(20,20,5,5),0);printf("CGPathIntersectsPath %d %d\n",CGPathIntersectsPath(p1,p1,false),CGPathIntersectsPath(p1,p2,false));
  printf("CFTimeZoneIsDaylightSavingTime %d %d\n",CFTimeZoneIsDaylightSavingTime(CFTimeZoneCreateWithName(0,CFSTR("Europe/London"),true),773000000),CFTimeZoneIsDaylightSavingTime(CFTimeZoneCreateWithName(0,CFSTR("Europe/London"),true),788000000));
  if(c<2)gl();puts("end");}return 0;}

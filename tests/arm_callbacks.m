// macOS calling back into the program with structures (video, media queues, MIDI), and functions with a changing number of arguments that are in no
// list (27 Dec 2026). Built for Intel and for ARM it has to print the same.
#import <Foundation/Foundation.h>
#import <CoreMedia/CoreMedia.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreMIDI/CoreMIDI.h>
#import <CoreGraphics/CoreGraphics.h>
#include <zlib.h>
#include <wchar.h>
#include <xlocale.h>
#include <curl/curl.h>
static void tm(const char*n,CMTime t){printf("%s %lld/%d %u",n,t.value,t.timescale,t.flags);}
static CMTime ts[3];
static CMTime pts(CMBufferRef b,void*r){return CFGetRetainCount(b)?ts[CFStringGetLength(b)-1]:kCMTimeInvalid;}
static CMTime dur(CMBufferRef b,void*r){return CMTimeMake(*(int*)r,30);}
static Boolean isready(CMBufferRef b,void*r){return CFStringGetLength(b)!=2;}
static CFComparisonResult cmp(CMBufferRef a,CMBufferRef b,void*r){return CMTimeCompare(pts(a,r),pts(b,r));}
static void midi(void*c,MIDITimeStamp t,MIDIUniversalMessage m){printf("midi %d at %llu type %d group %d note %d %d\n",*(int*)c,t,m.type,m.group,m.channelVoice1.note.number,m.channelVoice1.note.velocity);}
static void frame(void*r,void*s,OSStatus e,VTDecodeInfoFlags f,CVImageBufferRef b,CMTime p,CMTime d){printf("frame %d status %d %zux%zu",*(int*)r+(int)(long)s,e,b?CVPixelBufferGetWidth(b):0,b?CVPixelBufferGetHeight(b):0);tm(" pts",p);tm(" dur",d);puts("");}
static int gzv(gzFile g,const char*f,...){va_list v;va_start(v,f);int n=gzvprintf(g,f,v);va_end(v);return n;}
static int scv(const char*s,const char*f,...){va_list v;va_start(v,f);int n=vsscanf_l(s,LC_C_LOCALE,f,v);va_end(v);return n;}
static int cuv(char*b,const char*f,...){va_list v;va_start(v,f);int n=curl_mvsnprintf(b,60,f,v);va_end(v);return n;}
static int wsc(const wchar_t*s,const wchar_t*f,...){va_list v;va_start(v,f);int n=vswscanf(s,f,v);va_end(v);return n;}
int main(void){@autoreleasepool{setvbuf(stdout,0,_IONBF,0);
  int one=1;ts[0]=CMTimeMake(5,30);ts[1]=CMTimeMake(1,30);ts[2]=CMTimeMake(3,30);
  CMBufferCallbacks cb={0,&one,pts,pts,dur,isready,cmp,0,0};CMBufferQueueRef q=0;OSStatus e=CMBufferQueueCreate(0,0,&cb,&q);printf("CMBufferQueueCreate %d",e);
  CMBufferQueueEnqueue(q,CFSTR("a"));CMBufferQueueEnqueue(q,CFSTR("bb"));CMBufferQueueEnqueue(q,CFSTR("ccc"));
  tm(" first",CMBufferQueueGetFirstPresentationTimeStamp(q));tm(" min",CMBufferQueueGetMinPresentationTimeStamp(q));tm(" max",CMBufferQueueGetMaxPresentationTimeStamp(q));tm(" total",CMBufferQueueGetDuration(q));CFTypeRef o=CMBufferQueueDequeueAndRetain(q);printf(" out %ld ready %d\n",CFStringGetLength(o),CMBufferQueueDequeueIfDataReadyAndRetain(q)!=0);
  MIDIEventList l;MIDIEventPacket*p=MIDIEventListInit(&l,kMIDIProtocol_1_0);UInt32 w=MIDI1UPNoteOn(3,4,60,99);MIDIEventListAdd(&l,sizeof l,p,777,1,&w);MIDIEventListForEachEvent(&l,midi,&one);
  gzFile g=gzopen("/dev/null","wb");printf("gzprintf %d",gzprintf(g,"%d %s %.2f %c|",12345,"text",3.14159,'x'));gzclose(g);
  FILE*f=tmpfile();fputs("17 2.5 word",f);rewind(f);int i=0;float x=0;char s[20]="";int n=fwscanf(f,L"%d %f %s",&i,&x,s);printf(" fwscanf %d %d %.1f %s",n,i,x,s);rewind(f);
  int j=0;float y=0;char u[20]="";FILE*f2=tmpfile();fputs("18 3.5 other",f2);rewind(f2);n=fscanf_l(f2,LC_C_LOCALE,"%d %f %s",&j,&y,u);printf(" fscanf_l %d %d %.1f %s\n",n,j,y,u);
  g=gzopen("/dev/null","wb");printf("gzvprintf %d",gzv(g,"%s-%d-%.3f","list",6,2.25));gzclose(g);j=0;y=0;n=scv("44 5.25","%d %f",&j,&y);char cb2[60];printf(" vsscanf_l %d %d %.2f",n,j,y);n=cuv(cb2,"%d/%s/%.2f",9,"z",0.75);printf(" curl_mvsnprintf %d %s",n,cb2);n=wsc(L"71 8.5",L"%d %f",&j,&y);printf(" vswscanf %d %d %.1f\n",n,j,y);
  CURLM*m=curl_multi_init();printf("curl %d %d",curl_multi_setopt(m,CURLMOPT_MAXCONNECTS,5L),curl_multi_setopt(m,(CURLMoption)99999,5L));char c1[60];curl_msprintf(c1,"%d-%s-%.1f",7,"q",1.5);printf(" %s\n",c1);
  CGColorSpaceRef a=CGColorSpaceCreateWithName(kCGColorSpaceSRGB),b=CGColorSpaceCreateWithName(kCGColorSpaceDisplayP3);CGColorConversionInfoRef ci=CGColorConversionInfoCreateFromList(0,a,kCGColorConversionTransformFromSpace,kCGRenderingIntentDefault,b,kCGColorConversionTransformToSpace,kCGRenderingIntentDefault,NULL);printf("CGColorConversionInfoCreateFromList %d\n",ci!=0);
  __block NSMutableArray*out=[NSMutableArray array];VTCompressionSessionRef cs=0;e=VTCompressionSessionCreate(0,320,240,kCMVideoCodecType_H264,0,0,0,0,0,&cs);printf("encoder %d\n",e);
  if(!e){VTSessionSetProperty(cs,kVTCompressionPropertyKey_AllowFrameReordering,kCFBooleanFalse);
    for(int k=0;k<4;k++){CVPixelBufferRef pb=0;CVPixelBufferCreate(0,320,240,kCVPixelFormatType_32BGRA,(__bridge CFDictionaryRef)@{(id)kCVPixelBufferIOSurfacePropertiesKey:@{}},&pb);CVPixelBufferLockBaseAddress(pb,0);memset(CVPixelBufferGetBaseAddress(pb),40*k,CVPixelBufferGetDataSize(pb));CVPixelBufferUnlockBaseAddress(pb,0);
      e=VTCompressionSessionEncodeFrameWithOutputHandler(cs,pb,CMTimeMake(k*100+7,600),CMTimeMake(100,600),0,0,^(OSStatus st,VTEncodeInfoFlags fl,CMSampleBufferRef sb){if(sb)@synchronized(out){[out addObject:(__bridge id)sb];}});}
    VTCompressionSessionCompleteFrames(cs,kCMTimeInvalid);printf("encoded %lu\n",out.count);
    if(out.count){VTDecompressionOutputCallbackRecord r={frame,&one};VTDecompressionSessionRef ds=0;e=VTDecompressionSessionCreate(0,CMSampleBufferGetFormatDescription((__bridge CMSampleBufferRef)out[0]),0,0,&r,&ds);printf("decoder %d\n",e);
      if(!e){long k=0;for(id b in out){VTDecompressionSessionDecodeFrame(ds,(__bridge CMSampleBufferRef)b,0,(void*)(k++*10),0);VTDecompressionSessionWaitForAsynchronousFrames(ds);}VTDecompressionSessionInvalidate(ds);}}}
  puts("end");}return 0;}

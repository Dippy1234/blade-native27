// tests/arm_calls.m: what a call from ARM code into Apple's Intel libraries costs under the translator, ns each. By hand.
#import <Foundation/Foundation.h>
#include <mach/mach_time.h>
#include <os/lock.h>
#include <math.h>
#include <pthread.h>
static double now(void){static mach_timebase_info_data_t t;if(!t.denom)mach_timebase_info(&t);return (double)mach_absolute_time()*t.numer/t.denom;}
#define M(name,n,...) {double B_=1e9;for(int R_=0;R_<3;R_++){double A_=now();for(int i=0;i<n;i++){__VA_ARGS__;}double C_=(now()-A_)/n;if(C_<B_)B_=C_;}printf("%-26s %7.1f\n",name,B_);}
@interface A:NSObject{int v;}-(int)one;@end
@implementation A
-(int)one{__asm__ volatile("");return v;}
@end
static int cmp(const void*a,const void*b){return *(int*)a-*(int*)b;}
int main(void){@autoreleasepool{char b[256]={1},c[256];volatile double x=.5,y;volatile size_t z;void*volatile p;size_t(*volatile s)(const char*)=strlen;os_unfair_lock l=OS_UNFAIR_LOCK_INIT;pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
 A*a=[A new];NSObject*o=[NSObject new];NSString*q=@"abc";NSMutableArray*r=[NSMutableArray arrayWithObject:q];volatile NSUInteger w;int t[64];
 M("strlen direct",300000,z=strlen((char*)b)) M("strlen by pointer",300000,z=s((char*)b)) M("sin",300000,y=sin(x)) M("fmaf-free powf",300000,y=powf((float)x,1.5f)) M("memcpy 200",300000,memcpy(c,b,200);__asm__ volatile(""::"r"(c):"memory")) M("memset 200",300000,memset(c,i,200);__asm__ volatile(""::"r"(c):"memory"))
 M("malloc+free 64",200000,p=malloc(64);free(p)) M("unfair lock+unlock",200000,os_unfair_lock_lock(&l);os_unfair_lock_unlock(&l)) M("mutex lock+unlock",200000,pthread_mutex_lock(&m);pthread_mutex_unlock(&m)) M("mach_absolute_time",200000,z=mach_absolute_time()) M("pthread_getspecific",200000,p=pthread_getspecific(300)) M("getpid",200000,w=getpid())
 M("objc own method",300000,[a one]) M("objc retain+release",200000,CFRetain((CFTypeRef)o);CFRelease((CFTypeRef)o)) M("objc native method",200000,w=[q length]) M("objc 1 argument",200000,p=(__bridge void*)[r objectAtIndex:0]) M("snprintf",20000,snprintf(c,99,"%d %s",i,"x")) M("qsort 64 (callback)",2000,for(int k=0;k<64;k++)t[k]=(k*37)%64;qsort(t,64,4,cmp))
}}

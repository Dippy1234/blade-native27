// tests/messages.m: messages between ARM code and Apple's Intel libraries under the translator: blocks as arguments and receivers, short results, exceptions
// through both, forwarding, methods exchanged or added later, super, many arguments, threads. Prints its results; an Intel build must print the same. Part of tests/test_fused.py.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <pthread.h>
@interface Base:NSObject{@public int v;}-(int)one;-(BOOL)yes:(int)x;-(short)small:(int)x;-(double)d:(double)a f:(float)b i:(int)c;-(NSRange)range:(NSRange)r;-(void)raise:(NSString*)s;-(NSInteger)sum:(int)a b:(int)b c:(int)c d:(int)d e:(int)e f:(int)f g:(int)g h:(int)h i:(int)i;@end
@implementation Base
-(int)one{return v+1;} -(BOOL)yes:(int)x{return x&1;} -(short)small:(int)x{return (short)x;} -(double)d:(double)a f:(float)b i:(int)c{return a*b+c;} -(NSRange)range:(NSRange)r{r.length+=v;return r;}
-(void)raise:(NSString*)s{[NSException raise:@"Mine" format:@"%@ %d",s,v];}
-(NSInteger)sum:(int)a b:(int)b c:(int)c d:(int)d e:(int)e f:(int)f g:(int)g h:(int)h i:(int)i{return a+2*b+3*c+4*d+5*e+6*f+7*g+8*h+9*(NSInteger)i;}
@end
@interface Kid:Base @end
@implementation Kid
-(int)one{return [super one]*10;}
-(id)forwardingTargetForSelector:(SEL)s{return s==@selector(uppercaseString)?@"forwarded":[super forwardingTargetForSelector:s];}
+(BOOL)resolveInstanceMethod:(SEL)s{if(s!=@selector(late))return [super resolveInstanceMethod:s];return class_addMethod(self,s,imp_implementationWithBlock(^int(id me){return 77;}),"i@:");}
@end
@interface Kid(late)-(int)late;-(int)never;@end
static int two(id me,SEL s){return 222;}
static void*many(void*x){Base*b=(__bridge Base*)x;long n=0;for(int i=0;i<100000;i++){n+=[b one];n+=[@"abcd" length];if(!(i%1000))@autoreleasepool{n+=[[NSString stringWithFormat:@"%d",i] length];}}return (void*)n;}
extern id objc_retain(id);extern void objc_release(id);extern id objc_autorelease(id);extern id objc_alloc_init(Class);extern id objc_loadWeakRetained(id*);extern id objc_initWeak(id*,id);extern void objc_destroyWeak(id*);extern id objc_retainAutoreleasedReturnValue(id);extern void*objc_autoreleasePoolPush(void);extern void objc_autoreleasePoolPop(void*);
#ifdef __arm64__
#define KEEP(x) ({id r_;__asm__ volatile("mov x19,%1\n bl _objc_retain_x19\n mov %0,x0":"=r"(r_):"r"(x):"x0","x1","x2","x3","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17","x19","x30","cc","memory");r_;})
#define DROP(x) ({__asm__ volatile("mov x20,%0\n bl _objc_release_x20"::"r"(x):"x0","x1","x2","x3","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17","x20","x30","cc","memory");})
#else
#define KEEP objc_retain
#define DROP objc_release
#endif
static int gone,kept,dropped;
@interface Own:NSObject @end
@implementation Own
-(id)retain{kept++;return [super retain];} -(oneway void)release{dropped++;[super release];} -(void)dealloc{gone++;[super dealloc];}
@end
@interface Plain:NSObject @end
@implementation Plain
+(void)initialize{printf("initialize\n");} -(void)dealloc{gone+=10;[super dealloc];}
@end
static void ownership(void){
 Own*o=[Own new];for(int i=0;i<5;i++){objc_retain(o);KEEP(o);}for(int i=0;i<10;i++)i&1?objc_release(o):DROP(o);CFRetain((CFTypeRef)o);CFRelease((CFTypeRef)o);printf("own %d %d %lu %d ",kept,dropped,(unsigned long)[o retainCount],gone);[o release];printf("%d\n",gone);
 id w=0,p=objc_alloc_init([Plain class]);objc_initWeak(&w,p);id again=objc_loadWeakRetained(&w);printf("weak %d ",again==p);objc_release(again);DROP(p);printf("%d %d\n",objc_loadWeakRetained(&w)==nil,gone);objc_destroyWeak(&w);
 void*pool=objc_autoreleasePoolPush();for(int i=0;i<100;i++)objc_autorelease([Plain new]);int g=gone;objc_autoreleasePoolPop(pool);printf("pool %d %d nil %d\n",g,gone,KEEP(nil)==nil);
 Plain*inside=[Plain new];int n=5;id b=^int{return n+(inside!=nil);};printf("stack block %d ",((int(^)(void))objc_retain(b))());objc_release(b);id c=[b copy];[inside release];objc_retain(c);KEEP(c);CFRetain((CFTypeRef)c);DROP(c);CFRelease((CFTypeRef)c);objc_release(c);printf("heap %d %d ",((int(^)(void))c)(),gone);objc_release(c);printf("%d\n",gone);
 dispatch_queue_t q=dispatch_queue_create("t",0);__block int sum=0;for(int i=0;i<50;i++){id e=[^{sum+=i;} copy];dispatch_async(q,e);objc_release(e);}dispatch_sync(q,^{});printf("queue %d tagged %d\n",sum,[KEEP(@(7)) intValue]);
}
int main(void){@autoreleasepool{ownership();
 Base*b=[Base new];Kid*k=[Kid new];b->v=4;k->v=6;id no=nil;
 printf("own %d %d %d %d %d %g %ld\n",[b one],[k one],[b yes:3],[b yes:2],[b small:0x18000],[b d:1.5 f:2 i:3],(long)[b sum:1 b:2 c:3 d:4 e:5 f:6 g:7 h:8 i:9]);
 NSRange r=[b range:NSMakeRange(3,5)];printf("struct %lu %lu nil %d %lu\n",r.location,r.length,[no one],(unsigned long)[no length]);
 NSMutableArray*a=[NSMutableArray array];for(int i=0;i<20;i++)[a addObject:@(i*7%20)];
 __block int seen=0;[a enumerateObjectsUsingBlock:^(id o,NSUInteger i,BOOL*stop){seen+=[o intValue]*(int)i;if(i==15)*stop=YES;}];
 [a sortUsingComparator:^(id x,id y){return [x compare:y];}];printf("blocks %d %s\n",seen,[[a componentsJoinedByString:@","] UTF8String]);
 NSArray*f=[a filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(id o,NSDictionary*d){return [o intValue]%3==0;}]];printf("predicate %lu\n",(unsigned long)[f count]);
 __block int called=0;void(^mine)(void)=^{called++;};id copied=[mine copy];((void(^)(void))copied)();NSBlockOperation*op=[NSBlockOperation blockOperationWithBlock:^{called+=10;}];[op addExecutionBlock:^{called+=100;}];[op setQueuePriority:NSOperationQueuePriorityHigh];
 NSOperationQueue*q=[NSOperationQueue new];q.maxConcurrentOperationCount=1;[op setCompletionBlock:nil];[q addOperation:op];[q waitUntilAllOperationsAreFinished];printf("block receiver and operations %d\n",called);
 [NSThread detachNewThreadWithBlock:^{called+=1000;}];for(int i=0;i<2000&&called<1000;i++)usleep(1000);printf("thread block %d\n",called);
 printf("format %s | %s\n",[[NSString stringWithFormat:@"%@ %d %.2f %s %c %lld",@"x",5,2.5,"y",'z',1ll<<40] UTF8String],[[NSArray arrayWithObjects:@"a",@"b",@"c",@"d",@"e",@"f",@"g",@"h",@"i",nil].description UTF8String]);
 NSDictionary*d=[NSDictionary dictionaryWithObjectsAndKeys:@1,@"one",@2,@"two",nil];printf("numbers %d %d %c %d %d %.1f\n",[d[@"two"] intValue],[@"yes" boolValue],[@'q' charValue],[@(-3) shortValue],[@"abc" isEqualToString:@"abc"],[@1.5 doubleValue]);
 @try{[b raise:@"thrown"];}@catch(NSException*e){printf("caught %s\n",e.reason.UTF8String);}
 @try{[a objectAtIndex:99];}@catch(NSException*e){printf("caught %s\n",e.name.UTF8String);}
 @try{[a enumerateObjectsUsingBlock:^(id o,NSUInteger i,BOOL*stop){if(i==3)[b raise:@"through native"];}];}@catch(NSException*e){printf("caught %s\n",e.reason.UTF8String);}@finally{printf("finally\n");}
 @try{[k never];}@catch(NSException*e){printf("caught %s\n",e.name.UTF8String);}
 printf("forward %s late %d %d\n",[[(id)k uppercaseString] UTF8String],[k late],[k late]);
 int before=0;for(int i=0;i<1000;i++)before+=[b one];method_setImplementation(class_getInstanceMethod([Base class],@selector(one)),(IMP)two);printf("changed %d %d %d\n",before,[b one],[k one]);
 Method m1=class_getInstanceMethod([NSString class],@selector(lowercaseString)),m2=class_getInstanceMethod([NSString class],@selector(uppercaseString));NSString*s=[NSMutableString stringWithString:@"MiXed"];for(int i=0;i<3;i++)[s lowercaseString];method_exchangeImplementations(m1,m2);NSString*x=[s lowercaseString],*y=[s uppercaseString];method_exchangeImplementations(m1,m2);printf("exchanged %s %s %s\n",x.UTF8String,y.UTF8String,[s lowercaseString].UTF8String);
 NSInvocation*v=[NSInvocation invocationWithMethodSignature:[b methodSignatureForSelector:@selector(small:)]];int arg=70000;short res=0;v.selector=@selector(small:);[v setArgument:&arg atIndex:2];[v invokeWithTarget:b];[v getReturnValue:&res];printf("invocation %d perform %s\n",res,[[@"ab" performSelector:@selector(stringByAppendingString:) withObject:@"cd"] UTF8String]);
 pthread_t t[4];long n=0;for(int i=0;i<4;i++)pthread_create(&t[i],0,many,(__bridge void*)b);for(int i=0;i<4;i++){void*z;pthread_join(t[i],&z);n+=(long)z;}printf("threads %ld\n",n);
}}

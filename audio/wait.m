// audio/wait.m: until somebody has logged in, macOS's sound helper (audiomxd) asks Bluetooth's library for a connection, is told at once that the
// service died, and asks again without a pause: 9,000 times a second, each time with a question to configd. Here: at most one try a second.
// A first try, or one after a quiet second, goes ahead at once. Does nothing where the class or method is missing.
#import <objc/runtime.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <time.h>
#ifndef LOOPS
#define LOOPS "MXAudioAccessoryServices"           // tests/test_audio_wait.py has its own
#endif
static void (*before)(id,SEL);
static _Atomic uint64_t last;
static void later(id me,SEL s){
    const uint64_t second=1000000000ull,now=clock_gettime_nsec_np(CLOCK_UPTIME_RAW),was=atomic_exchange(&last,now);
    if(!was||now-was>=second){before(me,s);return;}
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,second),dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{atomic_store(&last,clock_gettime_nsec_np(CLOCK_UPTIME_RAW));before(me,s);});
}
__attribute__((constructor))static void start(void){
    Class c=objc_getClass(LOOPS);Method m=c?class_getInstanceMethod(c,sel_registerName("handleServerDeath")):0;
    if(m)before=(void(*)(id,SEL))method_setImplementation(m,(IMP)later);
}

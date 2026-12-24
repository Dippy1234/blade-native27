// spotlight/missing.m: a method Apple's Intel SpotlightDaemon calls but no Intel library has (27.3.1): the search helper died of it at a query.
// The answer is an optional setting for the ranking; none = the default. Does nothing where macOS has the method itself.
#import <objc/runtime.h>
#include <dlfcn.h>
static void*none(id me,SEL s){return 0;}
__attribute__((constructor))static void start(void){
    dlopen("/System/Library/Frameworks/CoreSpotlight.framework/CoreSpotlight",RTLD_LAZY);      // the helper uses it anyway
    Class c=objc_getClass("CSSearchQueryContext");SEL s=sel_registerName("compiledRankingFactsConfiguration");
    if(c&&!class_getInstanceMethod(c,s))class_addMethod(c,s,(IMP)none,"^v@:");
}

// clang++ -std=c++20 tests/screen_memory.cpp && ./a.out     (the function is cut out of rootprobe/gpu/drm_core.h by the test script)
#include <cstdint>
#include <cstdio>
#include "gpu_may_take.inc"
int main(){const uint64_t M=1<<20,L=6144*M;int bad=0;auto is=[&](const char*w,bool got,bool want){printf("%s %s\n",got==want?"ok   ":"WRONG",w);bad+=got!=want;};
	is("another program below the limit",gpu_may_take(5000*M,44*M,L,false),true);
	is("another program up to the limit exactly",gpu_may_take(6100*M,44*M,L,false),true);
	is("another program past the limit",gpu_may_take(6101*M,44*M,L,false),false);
	is("the desktop when the others filled it (today's crash)",gpu_may_take(6140*M,44*M,L,true),true);
	is("another program while the desktop is past the limit",gpu_may_take(6500*M,1*M,L,false),false);
	is("the desktop up to its share",gpu_may_take(7124*M,44*M,L,true),true);
	is("the desktop past its share",gpu_may_take(7125*M,44*M,L,true),false);
	is("a size that would wrap round",gpu_may_take(100*M,~0ull&~4095ull,L,true),false);
	is("one program up to half of the limit",gpu_app_may_take(3000*M,3000*M,72*M,L),true);
	is("one program past half of the limit",gpu_app_may_take(3000*M,3000*M,73*M,L),false);
	is("all programs together, the desktop's part left alone",gpu_app_may_take(5100*M,100*M,20*M,L),true);
	is("all programs together past their part",gpu_app_may_take(5100*M,100*M,21*M,L),false);
	is("then the desktop still gets 2 GB",gpu_may_take(5120*M,2048*M,L,true),true);
	is("one program, a size that would wrap round",gpu_app_may_take(1*M,1*M,~0ull&~4095ull,L),false);
	puts(bad?"FAILED":"all checks passed");return bad;}

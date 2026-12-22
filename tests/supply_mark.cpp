// clang++ -std=c++20 tests/supply_mark.cpp && ./a.out
#include "../rootprobe/gpu/supply.h"
#include <cstdio>
int main(){int bad=0;auto is=[&](const char*w,uint32_t got,uint32_t want){printf("%s %s %#x\n",got==want?"ok   ":"WRONG",w,got);bad+=got!=want;};
	const uint32_t buf=0x3bfu<<16,row=9600;auto m=[](uint32_t l,uint32_t b){return 1u<<31|l<<14|b;};
	is("Surface, a low mark goes up to 12 rows of 19 blocks",supply_mark(m(2,40),buf,row),m(12,228));
	is("a higher mark stays",supply_mark(m(16,320),buf,row),m(16,320));
	is("off stays off",supply_mark(m(2,40)&~(1u<<31),buf,row),0);
	is("lines ignored: a form we do not know",supply_mark(m(2,40)|1u<<30,buf,row),0);
	is("a small buffer: left alone",supply_mark(m(2,40),0x13fu<<16,row),0);
	is("no buffer",supply_mark(m(2,40),0,row),0);
	is("Blade 2560x1440 rows",supply_mark(m(2,40),buf,10240),m(12,240));
	puts(bad?"FAILED":"all checks passed");return bad;}

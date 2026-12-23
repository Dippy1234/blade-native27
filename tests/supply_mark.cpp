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
	// Worked out by hand from Linux' formulas: 2400 dots of 2560, 522 MHz: 4.9 us a line, 20 blocks a line.
	const supply_screen s={522000,2560,36};
	is("level of 3 us: less than a line",supply_level(&s,2400,896,3),m(1,20));
	is("50 us: 11 lines",supply_level(&s,2400,896,50),m(11,221));
	is("150 us: 31 lines, the most",supply_level(&s,2400,896,150),m(31,621));
	is("157 us: too many lines",supply_level(&s,2400,896,157),0);
	is("too small a part of the buffer",supply_level(&s,2400,200,50),0);
	is("pointer, 50 us",supply_level(&s,256,128,50),m(11,34));is("pointer, 150 us",supply_level(&s,256,128,150),m(31,94));
	is("level without a time",supply_level(&s,2400,896,0),0);const supply_screen shorter={522000,2560,12};
	is("the pause is too short",supply_level(&shorter,2400,896,50),0);
	uint32_t t[SUPPLY_LEVELS];supply_times(0x36360300,0x00006356,t);is("times: first at 0, 3 more",t[0]<<24|t[1]<<16|t[2]<<8|t[3],4u<<24|6u<<16|57u<<8|57);is("the last two",t[4]<<8|t[5],0x5966);
	supply_times(0x36000502,0x6356,t);is("times: nothing behind a 0",t[0]<<24|t[1]<<16|t[2]<<8|t[3],3u<<24|5u<<16);
	puts(bad?"FAILED":"all checks passed");return bad;}

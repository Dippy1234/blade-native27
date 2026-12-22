// clang++ -O2 -std=c++20 -Imetal/kext tests/blade_copy.cpp && ./a.out
// The copy puts the same bytes there and none beside them, and leaves none of the written lines in the cache.
#include "blade_copy.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <x86intrin.h>
static unsigned long long ticks(const uint8_t *p){unsigned a;_mm_mfence();auto t=__rdtscp(&a);_mm_lfence();(void)*(volatile const uint8_t*)p;_mm_lfence();return __rdtscp(&a)-t;}
static int slow(const uint8_t *p,size_t n){int k=0,all=0;		// one line of each page, pages in a mixed order: nothing to guess ahead
	const size_t pages=n/4096;for(size_t i=0;i<pages;i++){const size_t g=(i*37+11)%pages;k+=ticks(p+g*4096+(g*29%64)*64)>150;all++;}return k*100/all;}
int main(){
	const size_t n=2400*1600*4;uint8_t *a=(uint8_t*)aligned_alloc(4096,n+4096),*b=(uint8_t*)aligned_alloc(4096,n+4096);bool ok=true;
	for(size_t i=0;i<n+4096;i++)a[i]=(uint8_t)(i*31+(i>>9));
	for(size_t size:{(size_t)0,(size_t)4,(size_t)60,(size_t)64,(size_t)100,(size_t)9600,(size_t)8191,n}){
		memset(b,0xAA,n+4096);bladeScreenCopy(b+64,a+4,size);bool good=!memcmp(b+64,a+4,size);
		for(size_t i=0;i<64;i++)good=good&&b[i]==0xAA&&b[64+size+i]==0xAA;
		printf("%8zu bytes %s\n",size,good?"right":"WRONG");ok=ok&&good;}
	const size_t part=256<<10;
	size_t left=part;void *to=b;const void *from=a;__asm__ volatile("rep movsb":"+c"(left),"+D"(to),"+S"(from)::"memory");		// the kernel's memcpy
	int before=slow(b,part);bladeScreenCopy(b,a,part);int after=slow(b,part);
	printf("not in the cache after the kernel's memcpy %d%%, after bladeScreenCopy %d%%\n",before,after);
	auto time=[&](auto f){double best=1e9;for(int i=0;i<30;i++){auto t=std::chrono::steady_clock::now();f();best=std::min(best,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count());}return best;};
	printf("a whole picture: memcpy %.2f ms, bladeScreenCopy %.2f ms\n",time([&]{memcpy(b,a,n);}),time([&]{bladeScreenCopy(b,a,n);}));
	puts(ok&&after>before+40?"all checks passed":"FAILED");return !(ok&&after>before+40);}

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
	memset(a,0xff,n);memset(a+64*1000,0,64*5);const BladeBlank blank=bladeScreenCopy(b,a,n);
	ok=ok&&blank.lines==5&&blank.first==64000&&blank.last==64*1004&&!memcmp(a,b,n)&&!bladeScreenCopy(b,a,64000).lines;
	static uint8_t *late;late=a;uint32_t useless=0;		// painted during the wait: the second try brings it
	BladePicture p=bladePictureCopy(b,9600,a,9600,9600,1600,[](unsigned){memset(late+64000,0xff,320);},&useless);
	ok=ok&&p.tried&&p.found.lines==5&&p.emptied==5&&p.later==0&&!useless&&!memcmp(a,b,n);
	memset(a,0,64);int tries=0;for(int i=0;i<200;i++)tries+=bladePictureCopy(b,4096,a,4096,4096,1,[](unsigned){},&useless).tried;		// blank in truth
	printf("blank lines %s, %d tries of 200\n",ok?"right":"WRONG",tries);ok=ok&&tries>=8&&tries<=12;
	const size_t row=9728,rows=1500;for(size_t i=0;i<row*rows;i++)a[i]=(uint8_t)(i*7+(i>>8))|1;		// as WindowServer's: longer rows than the screen's
	for(size_t y=0;y<rows;y++)memset(a+y*row+9600,0,128);memset(a+700*row+128,0,128);memset(a+900*row,0,64);
	p=bladePictureCopy(b,9600,a,row,9600,rows,[](unsigned){},&(useless=0));bool same=true;for(size_t y=0;y<rows;y++)same=same&&!memcmp(b+y*9600,a+y*row,9600);
	printf("longer rows: %s, %zu blank, rows %zu to %zu\n",same?"right":"WRONG",p.found.lines,p.found.first/9600,p.found.last/9600);
	ok=ok&&same&&p.found.lines==3&&p.found.first/9600==700&&p.found.last/9600==900;
	printf("a picture with the cache emptied: %.2f ms\n",time([&]{bladeForget(a,n);bladeScreenCopy(b,a,n);}));
	puts(ok&&after>before+40?"all checks passed":"FAILED");return !(ok&&after>before+40);}

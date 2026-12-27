// hao/pagesum.inc against CommonCrypto, and that it finds a changed byte anywhere. Then its speed.
#include <CommonCrypto/CommonDigest.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "pagesum.inc"
static int old_chip;uint64_t hao_cpu_host(void){return old_chip?0:HAO_CPU_SHA;}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(void){size_t len=200u<<20;uint8_t*m=malloc(len);uint64_t s=88172645463325252ull;for(size_t i=0;i<len/8;i++){s^=s<<13;s^=s>>7;s^=s<<17;((uint64_t*)m)[i]=s;}
 int bad=0;for(old_chip=0;old_chip<2;old_chip++)for(int shift=12;shift<=14;shift+=2){uint64_t page=1ull<<shift,n=len/page;uint8_t*h=malloc(n*32);double a=now();for(uint64_t i=0;i<n;i++)CC_SHA256(m+i*page,(CC_LONG)page,h+32*i);double b=now();
  if(ps_whole(m,h,32,page,n)!=n)bad++,puts("wrong hash");double c=now();printf("%s%2llu KB pages: CommonCrypto %.0f ms, ours %.0f ms\n",old_chip?"older chip, ":"",page>>10,(b-a)*1e3,(c-b)*1e3);
  for(int k=0;k<40;k++){s^=s<<13;s^=s>>7;s^=s<<17;uint64_t at=k<2?(k?len-1:0):s%len;m[at]^=1<<(k&7);if(ps_whole(m,h,32,page,n)!=at/page)bad++,puts("missed a change");m[at]^=1<<(k&7);}
  for(uint64_t q=0;q<9;q++)if(ps_whole(m,h,32,page,q)!=q)bad++,puts("wrong count");
  free(h);}
 puts(bad?"FAILED":"page sums: all right");return bad!=0;}

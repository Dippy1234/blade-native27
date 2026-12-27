/* The forms of arm_branches.h on edge and random values; prints one sum per form. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "arm_branches.h"
static uint64_t s=88172645463325252ull;static uint64_t rnd(void){s^=s<<13;s^=s>>7;s^=s<<17;return s;}
int main(void){static const uint64_t E[]={0,1,2,~0ull,1ull<<63,(1ull<<63)-1,1ull<<31,(1ull<<31)-1,0xffffffffull,1ull<<32,4095,4096};
static _Alignas(64) uint64_t mem[128];uint64_t box[7];
for(int k=0;k<FORMS;k++){uint64_t h=1469598103934665603ull;for(int i=0;i<344;i++){
 for(int j=0;j<128;j++)mem[j]=rnd();
 box[0]=i<144?E[i%12]:rnd();box[1]=i<144?E[i/12]:i%3?rnd():box[0];
 register void*b __asm__("x8")=box;register void*m __asm__("x7")=mem+64;register void(*f)(void)__asm__("x9")=T[k].f;
 __asm__ volatile("blr x9":"+r"(b),"+r"(m),"+r"(f)::"x0","x1","x2","x3","x4","x5","x6","x30","v0","cc","memory");
 for(int j=0;j<7;j++)h=(h^box[j])*1099511628211ull;for(int j=0;j<128;j++)h=(h^mem[j])*1099511628211ull;}
 printf("%016llx %s\n",(unsigned long long)h,T[k].n);}return 0;}

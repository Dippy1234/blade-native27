#pragma once
// SHA-256 with the processor's own instructions (Tiger Lake has them): the 131 MB kernel file is checked in a fraction of the time. collection.h
// keeps the plain way for a processor without them; both must give the same digest (tests/sha_fast.c).
#include <immintrin.h>
static int sha_has(void){
 D a=0,b,c,d;
 __asm__ volatile("cpuid":"+a"(a),"=b"(b),"=c"(c),"=d"(d));if(a<7)return 0;
 a=1;__asm__ volatile("cpuid":"+a"(a),"=b"(b),"=c"(c),"=d"(d));if(!(c>>9&1)||!(c>>19&1))return 0;      // SSSE3, SSE4.1
 a=7;c=0;__asm__ volatile("cpuid":"+a"(a),"=b"(b),"+c"(c),"=d"(d));return b>>29&1;
}
__attribute__((target("sha,sse4.1,ssse3"))) static void sha_fast(D *v,const B *p,U blocks){
 const __m128i turn=_mm_set_epi64x(0x0c0d0e0f08090a0bULL,0x0405060700010203ULL);
 __m128i t=_mm_shuffle_epi32(_mm_loadu_si128((const __m128i*)v),0xb1),s1=_mm_shuffle_epi32(_mm_loadu_si128((const __m128i*)(v+4)),0x1b);
 __m128i s0=_mm_alignr_epi8(t,s1,8);s1=_mm_blend_epi16(s1,t,0xf0);
 for(;blocks;blocks--,p+=64){
  const __m128i was0=s0,was1=s1;__m128i m[4];
  for(int i=0;i<16;i++){
   __m128i w;
   if(i<4)w=m[i]=_mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(p+16*i)),turn);
   else{
    const __m128i m1=m[(i+1)&3],m2=m[(i+2)&3],m3=m[(i+3)&3];
    w=m[i&3]=_mm_sha256msg2_epu32(_mm_add_epi32(_mm_sha256msg1_epu32(m[i&3],m1),_mm_alignr_epi8(m3,m2,4)),m3);
   }
   w=_mm_add_epi32(w,_mm_loadu_si128((const __m128i*)(sha_round+4*i)));
   s1=_mm_sha256rnds2_epu32(s1,s0,w);s0=_mm_sha256rnds2_epu32(s0,s1,_mm_shuffle_epi32(w,0x0e));
  }
  s0=_mm_add_epi32(s0,was0);s1=_mm_add_epi32(s1,was1);
 }
 t=_mm_shuffle_epi32(s0,0x1b);s1=_mm_shuffle_epi32(s1,0xb1);
 _mm_storeu_si128((__m128i*)v,_mm_blend_epi16(t,s1,0xf0));_mm_storeu_si128((__m128i*)(v+4),_mm_alignr_epi8(s1,t,8));
}

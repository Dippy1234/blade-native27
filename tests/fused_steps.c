/* tests/fused_steps.c: FRECPS and FRSQRTS (steps of 1/x and 1/sqrt(x)) on the operands of hao's fma_cases.h; "speed" times loops. Part of tests/test_fused.py. */
#include <arm_neon.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <string.h>
#include "fma_cases.h"
#define OP(name,text) static uint32_t name(uint32_t v[4][4],uint64_t cr,uint64_t sr){uint64_t so,keep;__asm__ volatile("ldp q0,q1,[%2]\nldr q2,[%2,#32]\nmrs %1,fpcr\nmsr fpcr,%3\nmsr fpsr,%4\nisb\n" text "\nmrs %0,fpsr\nmsr fpcr,%1\nstr q0,[%2]\n":"=&r"(so),"=&r"(keep):"r"(v),"r"(cr),"r"(sr):"v0","v1","v2","memory");return (uint32_t)so;}
OP(a,"frecps v0.4s,v1.4s,v2.4s") OP(b,"frecps v0.2s,v1.2s,v2.2s") OP(c,"frecps s0,s1,s2") OP(d,"frsqrts v0.4s,v1.4s,v2.4s") OP(e,"frsqrts v0.2s,v1.2s,v2.2s") OP(f,"frsqrts s0,s1,s2")
OP(g,"frecps v0.2d,v1.2d,v2.2d") OP(h,"frecps d0,d1,d2") OP(i,"frsqrts v0.2d,v1.2d,v2.2d") OP(j,"frsqrts d0,d1,d2") OP(k,"fmla v0.2s,v1.2s,v2.2s") OP(l,"fmsub s0,s1,s2,s0") OP(m,"fnmadd d0,d1,d2,d0")
static uint32_t (*const ops[])(uint32_t[4][4],uint64_t,uint64_t)={a,b,c,d,e,f,g,h,i,j,k,l,m};
static double now(void){mach_timebase_info_data_t t;mach_timebase_info(&t);return (double)mach_absolute_time()*t.numer/t.denom;}
int main(int n,char**v){
    if(n>1){float32x4_t s=vdupq_n_f32(1),x=vdupq_n_f32(1.0001f),y=vdupq_n_f32(.9998f);double t=now();for(int i=0;i<20000000;i++){s=vfmaq_f32(x,s,y);}double u=now();
        float64x2_t p=vdupq_n_f64(1),q=vdupq_n_f64(.9998);for(int i=0;i<20000000;i++)p=vfmaq_f64(q,p,q);double w=now();float32x4_t z=vdupq_n_f32(0),r=z;for(int i=0;i<20000000;i++)r=vfmaq_f32(r,z,x);double o=now();
        fprintf(stderr,"float x4 %.2f ns, double x2 %.2f ns, zeros %.2f ns (%g %g %g)\n",(u-t)/2e7,(w-u)/2e7,(o-w)/2e7,s[0],p[0],r[0]);return 0;}
    static const float near[]={0,-0.f,1,-1,2,.5f,1.5f,3,4,1e-38f,1.1754944e-38f,2.3509887e-38f,1.7014118e38f,3.4028235e38f,1e-45f,__builtin_inff()};uint64_t rng=0x1234567890abcdefull;
    for(unsigned o=0;o<13;o++)for(int cat=0;cat<=FC_N;cat++){uint64_t h=0xcbf29ce484222325ull;for(unsigned k=0;k<2500;k++){uint32_t s[4][4];
        for(int r=0;r<4;r++)for(int l=0;l<4;l++)s[r][l]=(uint32_t)fc_rnd(&rng);
        if((o>=6&&o<=9)||o==12)for(int l=0;l<2;l++){fma64_ops x=fma64_case(&rng,cat==FC_N?FC_SPECIAL:cat);if(cat==FC_N){double y=near[fc_rr(&rng,16)],z=near[fc_rr(&rng,16)],w=near[fc_rr(&rng,16)];if(fc_rr(&rng,3)==0)y*=0x1p900;memcpy(&x.a,&y,8);memcpy(&x.b,&z,8);memcpy(&x.c,&w,8);}memcpy(&s[1][2*l],&x.a,8);memcpy(&s[2][2*l],&x.b,8);memcpy(&s[0][2*l],&x.c,8);}
        else for(int l=0;l<4;l++){fma_ops x=fma_case(&rng,cat==FC_N?FC_SPECIAL:cat);if(cat==FC_N){float y=near[fc_rr(&rng,16)],z=near[fc_rr(&rng,16)],w=near[fc_rr(&rng,16)];if(fc_rr(&rng,2))y=-y;if(fc_rr(&rng,2))w=-w;memcpy(&x.a,&y,4);memcpy(&x.b,&z,4);memcpy(&x.c,&w,4);}s[1][l]=x.a;s[2][l]=x.b;s[0][l]=x.c;}
        uint64_t sr=k&16?0:fc_rnd(&rng)&0x0800009f;uint32_t so=ops[o](s,(uint64_t)(k&15)<<22,sr);for(int l=0;l<4;l++)h=(h^s[0][l])*0x100000001b3ull;h=(h^so)*0x100000001b3ull;}
        printf("%u %d %016llx\n",o,cat,(unsigned long long)h);}
}

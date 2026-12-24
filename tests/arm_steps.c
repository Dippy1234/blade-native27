/* tests/arm_steps.c: instructions hao/generated_code.py gave a fast way: zeros under every state of the sticky flags, averages, LDXR/STXR, CLREX.
 * Prints a hash of results and flags for each; the interpreter must print the same. "speed" times some. Part of tests/test_fused.py. */
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef unsigned long long u64;
static u64 seed=0x1234567890abcdefull;static u64 rnd(void){seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;}
#define OP(name,text) static u64 name(uint32_t v[3][4],u64 cr,u64 sr,u64 nz){u64 so,keep,f;__asm__ volatile("ldp q0,q1,[%3]\nldr q2,[%3,#32]\nmrs %1,fpcr\nmsr fpcr,%4\nmsr fpsr,%5\nmsr nzcv,%6\nisb\n" text "\nmrs %2,nzcv\nmrs %0,fpsr\nmsr fpcr,%1\nstr q0,[%3]\n":"=&r"(so),"=&r"(keep),"=&r"(f):"r"(v),"r"(cr),"r"(sr),"r"(nz):"v0","v1","v2","memory","cc");return so|f<<8;}
#define L(X) X(f0,"fadd v0.4s,v1.4s,v2.4s") X(f1,"fsub v0.4s,v1.4s,v2.4s") X(f2,"fmul v0.4s,v1.4s,v2.4s") X(f3,"fdiv v0.4s,v1.4s,v2.4s") X(f4,"fadd v0.2s,v1.2s,v2.2s") X(f5,"fmul v0.2s,v1.2s,v2.2s") X(f6,"fdiv v0.2s,v1.2s,v2.2s") X(f7,"fmul v0.4s,v1.4s,v2.s[1]") \
 X(f8,"faddp v0.4s,v1.4s,v2.4s") X(f9,"faddp v0.2s,v1.2s,v2.2s") X(f10,"faddp s0,v1.2s") X(f11,"fmul s0,s1,v2.s[2]") X(f12,"fnmul s0,s1,s2") X(f13,"fmla v0.4s,v1.4s,v2.4s") X(f14,"fmls v0.4s,v1.4s,v2.4s") X(f15,"fmla v0.4s,v1.4s,v2.s[0]") X(f16,"fmla v0.2s,v1.2s,v2.2s") X(f17,"fmadd s0,s1,s2,s0") X(f18,"fnmsub s0,s1,s2,s0") X(f19,"fmla s0,s1,v2.s[3]") \
 X(f20,"fmul s0,s1,s2") X(f21,"fdiv s0,s1,s2")
#define D(X) X(d0,"faddp v0.2d,v1.2d,v2.2d") X(d1,"faddp d0,v1.2d") X(d2,"fmul d0,d1,v2.d[1]") X(d3,"fmla v0.2d,v1.2d,v2.2d") X(d4,"fmadd d0,d1,d2,d0") X(d5,"fmul v0.2d,v1.2d,v2.2d") X(d6,"fmls d0,d1,v2.d[1]")
#define A(n,o) n(o,b,16) n(o,h,8) n(o,s,4) n(o,b,8) n(o,h,4) n(o,s,2)
#define I1(o,t,c) OP(o##_##t##c,#o " v0." #c #t ",v1." #c #t ",v2." #c #t)
#define I2(o,t,c) o##_##t##c,
#define ALL(n) A(n,uhadd) A(n,shadd) A(n,urhadd) A(n,srhadd) A(n,uhsub) A(n,shsub)
L(OP) D(OP) ALL(I1)
#define N(n,t) n,
static u64 (*const single[])(uint32_t[3][4],u64,u64,u64)={L(N)};static u64 (*const dbl[])(uint32_t[3][4],u64,u64,u64)={D(N)};static u64 (*const ints[])(uint32_t[3][4],u64,u64,u64)={ALL(I2)};
#define COUNT(a) (int)(sizeof a/sizeof*a)
static uint32_t awkward(int cat){static const uint32_t s[]={0,0x80000000,1,0x807fffff,0x00800000,0x80800000,0x00800001,0x7f7fffff,0x7f800000,0xff800000,0x7fc00000,0x7f800001,0x3f800000,0xbf800000,0x3f000000,0x4b800000};uint32_t r=(uint32_t)rnd();
    switch(cat){case 0:return r;case 1:return s[r&15];case 2:return r%3?(r&0x807fffff)|(1+(r>>23)%70)<<23:0;case 3:return r&3?(r&0x807fffff)|(120+(r>>23)%16)<<23:r<<31;default:return (r&0x80000000)|(r%5?0:0x3f800000);}}
static u64 awkward64(int cat){static const u64 s[]={0,1ull<<63,1,0x800fffffffffffffull,0x0010000000000000ull,0x8010000000000000ull,0x0010000000000001ull,0x7fefffffffffffffull,0x7ff0000000000000ull,0xfff0000000000000ull,0x7ff8000000000000ull,0x7ff0000000000001ull,0x3ff0000000000000ull,0xbff0000000000000ull,0x3fe0000000000000ull,0x4330000000000000ull};u64 r=rnd();
    switch(cat){case 0:return r;case 1:return s[r&15];case 2:return r%3?(r&0x800fffffffffffffull)|(1+(r>>52)%560)<<52:0;case 3:return r&3?(r&0x800fffffffffffffull)|(1015+(r>>52)%16)<<52:r<<63;default:return (r&1ull<<63)|(r%5?0:0x3ff0000000000000ull);}}
static u64 mix(u64 h,u64 x){return (h^x)*0x100000001b3ull;}
static double now(void){mach_timebase_info_data_t t;mach_timebase_info(&t);return (double)mach_absolute_time()*t.numer/t.denom;}

/* the locks: value, status, flags and memory after each of: plain pair, changed between, other address, other size, cleared, store without load */
#define X(ty,w,sfx,ld,st) static u64 lock_##ty##_##ld(void){u64 h=0;for(int how=0;how<7;how++)for(int k=0;k<8;k++){volatile ty m[4]={(ty)rnd(),(ty)rnd(),(ty)rnd(),(ty)rnd()};u64 v=~0ull,put=rnd(),f=rnd()&0xf0000000;uint32_t s=77;ty*p=(ty*)&m[1];uint8_t other=0;\
 __asm__ volatile("mov %0,#0\n msr nzcv,%4\n" "cmp %w5,#5\n b.eq 1f\n" #ld #sfx " %" #w "0,[%3]\n1: cmp %w5,#1\n b.ne 2f\n add x9,%0,#1\n str" #sfx " %" #w "9,[%3]\n2: cmp %w5,#2\n cinc x9,%3,eq\n cmp %w5,#3\n b.ne 3f\n ldxrb w10,[%7]\n3: cmp %w5,#4\n b.ne 4f\n clrex\n4: msr nzcv,%4\n" #st #sfx " %w1,%" #w "6,[%3]\n mrs x10,nzcv\n eor %0,%0,x10\n cmp %w5,#6\n b.ne 5f\n " #st #sfx " %w1,%" #w "6,[%3]\n5:\n":"=&r"(v),"=&r"(s),"+m"(m):"r"(p),"r"(f),"r"(how),"r"(put),"r"(&other),"i"(0),"r"((u64)~put):"x9","x10","cc","memory");\
 h=mix(mix(h,v),s);for(int i=0;i<4;i++)h=mix(h,m[i]);}return h;}
X(uint8_t,w,b,ldxr,stxr) X(uint16_t,w,h,ldaxr,stlxr) X(uint32_t,w,,ldxr,stlxr) X(uint64_t,x,,ldaxr,stxr)
static u64 zr(void){u64 m=rnd(),k=m;uint32_t s;__asm__ volatile("1: ldxr xzr,[%1]\n stxr %w0,xzr,[%1]\n cbnz %w0,1b\n":"=&r"(s):"r"(&m):"memory");uint32_t t;u64 at=(u64)&k;__asm__ volatile("prfm pldl1keep,[%1,%2]\n ldxr x9,[%1]\n add x9,x9,#3\n stxr w11,x9,[%1]\n mov %w0,w11\n":"=&r"(t):"r"(at),"r"(8ull):"x9","x11","memory");return mix(mix(mix(1,m),k),s+2*t);}
static u64 total;static _Atomic uint32_t word;
static void*adder(void*x){for(int i=0;i<200000;i++){uint32_t v,s;__asm__ volatile("1: ldaxr %w0,[%2]\n add %w0,%w0,#1\n stlxr %w1,%w0,[%2]\n cbnz %w1,1b\n":"=&r"(v),"=&r"(s):"r"(&word):"memory");}return 0;}
int main(int n,char**a){
    if(n>1){uint32_t v[3][4]={{0}};double t[7];u64 m=0,x;uint32_t s;t[0]=now();
#define TIME(k,text) for(int i=0;i<300000;i++)__asm__ volatile(text "\n" text "\n" text "\n" text "\n" text "\n" text "\n" text "\n" text "\n":"=&r"(x),"=&r"(s):"r"(&m):"v0","v1","v2","memory");t[k]=now();
        __asm__ volatile("msr fpcr,%0\n msr fpsr,%1\n movi v0.2d,#0\n movi v1.2d,#0\n fmov v2.4s,#1.5\n"::"r"(1ull<<24),"r"(0x98ull):"v0","v1","v2");
        TIME(1,"fmla v0.4s,v1.4s,v2.4s") TIME(2,"faddp v0.4s,v1.4s,v0.4s") TIME(3,"fmul s0,s1,v2.s[1]") TIME(4,"uhadd v0.16b,v1.16b,v2.16b") TIME(5,"ldaxr %0,[%2]\n stlxr %w1,%0,[%2]") TIME(6,"prfm pldl1keep,[%2,x3]")
        static const char*const w[]={"fmla zeros","faddp zeros","fmul lane zero","uhadd","ldaxr+stlxr","prfm"};for(int i=0;i<6;i++)fprintf(stderr,"%s %.1f ns  ",w[i],(t[i+1]-t[i])/2.4e6);fputc('\n',stderr);return 0;}
    uint32_t v[3][4];
    for(int k=0;k<COUNT(single)+COUNT(dbl);k++)for(int cat=0;cat<6;cat++){u64 h=0;int d=k>=COUNT(single);for(int i=0;i<1200;i++){
        for(int r=0;r<3;r++)for(int l=0;l<4;l++){if(!d)v[r][l]=awkward(cat);else if(!(l&1)){u64 x=awkward64(cat);memcpy(&v[r][l],&x,8);}}
        if(cat==5){memcpy(v[2],v[1],16);for(int l=0;l<4;l++)if(!d||l&1)v[2][l]^=(uint32_t)(rnd()&1)<<31;}   /* exact cancellation */
        u64 so=(d?dbl[k-COUNT(single)]:single[k])(v,(rnd()&15)<<22,rnd()&0x0800009f,rnd()&0xf0000000);h=mix(mix(h,(u64)v[0][1]<<32|v[0][0]),(u64)v[0][3]<<32|v[0][2]);h=mix(h,so);}
        printf("%d %d %016llx\n",k,cat,h);}
    for(int k=0;k<COUNT(ints);k++){u64 h=0;for(int i=0;i<1500;i++){for(int r=0;r<3;r++)for(int l=0;l<4;l++)v[r][l]=i%3?(uint32_t)rnd():(uint32_t)rnd()&0x81818181;u64 so=ints[k](v,0,0,rnd()&0xf0000000);h=mix(mix(mix(h,(u64)v[0][1]<<32|v[0][0]),(u64)v[0][3]<<32|v[0][2]),so);}printf("average %d %016llx\n",k,h);}
    printf("locks %016llx %016llx %016llx %016llx %016llx\n",lock_uint8_t_ldxr(),lock_uint16_t_ldaxr(),lock_uint32_t_ldxr(),lock_uint64_t_ldaxr(),zr());
    pthread_t t[4];for(int i=0;i<4;i++)pthread_create(&t[i],0,adder,0);for(int i=0;i<4;i++)pthread_join(t[i],0);printf("four threads counted %u\n",word);
}

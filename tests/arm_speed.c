/* tests/arm_speed.c: how long common ARM instructions take under the translator, in ns for each (loop taken off). Used by hand and by tests/test_fused.py. */
#include <mach/mach_time.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
static double now(void){static mach_timebase_info_data_t t;if(!t.denom)mach_timebase_info(&t);return (double)mach_absolute_time()*t.numer/t.denom;}
static uint64_t mem[64] __attribute__((aligned(64)));
#define X4(s) s s s s
#define X16(s) X4(X4(s))
#define T(name,setup,text) {double best=1e9;for(int r=0;r<3;r++){double a=now();__asm__ volatile(setup "\nmov x9,#30000\n1:\n" X16(text "\n") "subs x9,x9,#1\nb.ne 1b\n"::"r"(mem):"x1","x2","x3","x4","x5","x6","x7","x8","x9","x10","x11","x16","x17","x30","v0","v1","v2","v3","v4","v5","v6","v7","memory","cc");double b=(now()-a)/480000;if(b<best)best=b;}printf("%-18s %6.2f\n",name,best);}
#define FS "fmov v0.4s,#1.0\nfmov v1.4s,#1.5\nfmov v2.4s,#0.5\nmov x1,%0"
#define FD "fmov v0.2d,#1.0\nfmov v1.2d,#1.5\nfmov v2.2d,#0.5\nmov x1,%0"
__attribute__((noinline)) static void leaf(void){__asm__ volatile("");}
int main(void){ (void)leaf;
 T("add x","mov x1,#1","add x2,x1,x3") T("ldr x","mov x1,%0","ldr x2,[x1,#8]") T("str x","mov x1,%0","str x2,[x1,#8]")
 T("fadd s",FS,"fadd s3,s1,s2") T("fmul s",FS,"fmul s3,s1,s2") T("fadd d",FD,"fadd d3,d1,d2") T("fmul d",FD,"fmul d3,d1,d2") T("fsub d",FD,"fsub d3,d1,d2") T("fdiv d",FD,"fdiv d3,d1,d2") T("fsqrt d",FD,"fsqrt d3,d1")
 T("fadd 4s",FS,"fadd v3.4s,v1.4s,v2.4s") T("fmul 4s",FS,"fmul v3.4s,v1.4s,v2.4s") T("fmul 4s elem",FS,"fmul v3.4s,v1.4s,v2.s[1]") T("fadd 2d",FD,"fadd v3.2d,v1.2d,v2.2d") T("fdiv 4s",FS,"fdiv v3.4s,v1.4s,v2.4s") T("fmla 4s",FS,"fmla v3.4s,v1.4s,v2.4s") T("fmadd s",FS,"fmadd s3,s1,s2,s0")
 T("fmax 4s",FS,"fmax v3.4s,v1.4s,v2.4s") T("fminnm s",FS,"fminnm s3,s1,s2") T("fcmp s",FS,"fcmp s1,s2") T("fcmp+fcsel d",FD,"fcmp d1,d2\nfcsel d3,d1,d2,gt") T("fcmgt 4s",FS,"fcmgt v3.4s,v1.4s,v2.4s") T("fabs/fneg 4s",FS,"fabs v3.4s,v1.4s")
 T("fcvtzs w,s",FS,"fcvtzs w2,s1") T("scvtf s,w",FS,"scvtf s3,w1") T("ucvtf d,x",FD,"ucvtf d3,x1") T("fcvt d,s",FS,"fcvt d3,s1") T("fcvt s,d",FD,"fcvt s3,d1") T("fcvtzs 4s",FS,"fcvtzs v3.4s,v1.4s") T("scvtf 4s",FS,"scvtf v3.4s,v2.4s") T("frintm s",FS,"frintm s3,s1")
 T("frecpe 4s",FS,"frecpe v3.4s,v1.4s") T("frsqrte 4s",FS,"frsqrte v3.4s,v1.4s") T("frecps 4s",FS,"frecps v3.4s,v1.4s,v2.4s")
 T("dup elem",FS,"dup v3.4s,v1.s[2]") T("ext",FS,"ext v3.16b,v1.16b,v2.16b,#4") T("zip1 4s",FS,"zip1 v3.4s,v1.4s,v2.4s") T("tbl",FS,"tbl v3.16b,{v1.16b},v2.16b") T("ushl 4s",FS,"ushl v3.4s,v1.4s,v2.4s") T("sshl 8h",FS,"sshl v3.8h,v1.8h,v2.8h") T("shl 4s",FS,"shl v3.4s,v1.4s,#3") T("mul 4s",FS,"mul v3.4s,v1.4s,v2.4s") T("uaddlv",FS,"uaddlv h3,v1.16b") T("addv 4s",FS,"addv s3,v1.4s") T("cnt",FS,"cnt v3.16b,v1.16b") T("bsl",FS,"bsl v3.16b,v1.16b,v2.16b") T("ld4 4s",FS,"ld4 {v4.4s-v7.4s},[x1]") T("st4 4s",FS,"st4 {v4.4s-v7.4s},[x1]") T("umov w",FS,"umov w2,v1.s[1]") T("ins w",FS,"ins v3.s[1],w2")
 T("lsl x,x","mov x1,#3\nmov x2,#9","lsl x3,x2,x1") T("udiv","mov x1,#3\nmov x2,#99","udiv x3,x2,x1") T("adds+csel","mov x1,#3","subs x3,x1,#2\ncsel x4,x1,x3,hi") T("ccmp","mov x1,#3","cmp x1,#2\nccmp x1,#3,#0,hi") T("adcs","mov x1,#3","adds x3,x1,x2\nadcs x4,x1,x2") T("rbit","mov x1,#3","rbit x3,x1") T("clz","mov x1,#3","clz x3,x1") T("umulh","mov x1,#3","umulh x3,x1,x2") T("bfi","mov x1,#3","bfi x3,x1,#5,#7") T("pacia/autia","mov x1,%0\nmov x2,#0","pacia x1,x2\nautia x1,x2")
 T("ldar","mov x1,%0","ldar x2,[x1]") T("ldapr","mov x1,%0","ldapr x2,[x1]") T("ldapur","mov x1,%0","ldapur x2,[x1,#8]") T("stlr","mov x1,%0","stlr x2,[x1]") T("casal","mov x1,%0\nmov x2,#0","casal x2,x3,[x1]") T("ldaddal","mov x1,%0\nmov x2,#1","ldaddal x2,x3,[x1]") T("ldset (stset)","mov x1,%0\nmov x2,#1","stset x2,[x1]") T("ldxr+stxr","mov x1,%0","ldaxr x2,[x1]\nstlxr w3,x2,[x1]") T("clrex","","clrex") T("caspal","mov x1,%0\nmov x2,#0\nmov x3,#0\nmov x4,#0\nmov x5,#0","caspal x2,x3,x4,x5,[x1]") T("dmb ish","","dmb ish") T("mrs tpidr","","mrs x2,tpidrro_el0") T("mrs cntvct","","mrs x2,cntvct_el0") T("crc32x","mov x1,#3","crc32x w2,w2,x1") T("crc32cx","mov x1,#3","crc32cx w2,w2,x1") T("sdot 4s",FS,"sdot v3.4s,v1.16b,v2.16b")
 T("b (taken)","","b 2f\n2:") T("b.cond taken","cmp xzr,xzr","b.eq 2f\nnop\n2:") T("cbz not taken","mov x1,#3","cbz x1,1b") T("bl+ret","b 3f\n2:ret\n3:","bl 2b") 
 {void*volatile p=leaf;double a=now();for(int i=0;i<1000000;i++)((void(*)(void))p)();printf("%-18s %6.2f\n","blr+ret",(now()-a)/1e6);a=now();size_t(*volatile s)(const char*)=strlen;for(int i=0;i<1000000;i++)s("abc");printf("%-18s %6.2f\n","strlen (native)",(now()-a)/1e6);a=now();for(int i=0;i<300000;i++)free(malloc(64));printf("%-18s %6.2f\n","malloc+free",(now()-a)/3e5);}
}

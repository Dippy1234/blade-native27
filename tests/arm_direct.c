// Instructions that got a direct form: SHA-256, LDAPUR/LDAPURS/STLUR, UMAXP. Each against a plain calculation, with registers that overlap too.
#include <arm_neon.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint64_t s=88172645463325252ull;
static uint64_t rnd(void){s^=s<<13;s^=s>>7;s^=s<<17;return s;}
static uint32_t ror(uint32_t x,int n){return x>>n|x<<(32-n);}
static void hash(uint32_t x[4],uint32_t y[4],const uint32_t w[4]){for(int e=0;e<4;e++){uint32_t t=y[3]+(ror(y[0],6)^ror(y[0],11)^ror(y[0],25))+((y[0]&y[1])^(~y[0]&y[2]))+w[e];
 uint32_t n=t+(ror(x[0],2)^ror(x[0],13)^ror(x[0],22))+((x[0]&x[1])^(x[0]&x[2])^(x[1]&x[2])),d=x[3]+t;
 x[3]=x[2];x[2]=x[1];x[1]=x[0];x[0]=n;y[3]=y[2];y[2]=y[1];y[1]=y[0];y[0]=d;}}
static int bad;
#define CK(name,a,b,n) do{if(memcmp(a,b,n)&&bad++<20)printf("wrong: %s\n",name);}while(0)
#define OP3(ins,d,n,m) __asm__ volatile("ldr q0,[%0]\nldr q1,[%1]\nldr q2,[%2]\n" ins "\nstr q0,[%0]":: "r"(d),"r"(n),"r"(m):"v0","v1","v2","memory")
int main(void){
 for(int k=0;k<200000;k++){
  uint32_t a[4],b[4],w[4],x[4],y[4],r[4];uint64_t q[6];for(int j=0;j<6;j++)q[j]=rnd();memcpy(a,q,16);memcpy(b,q+2,16);memcpy(w,q+4,16);
  memcpy(x,a,16);memcpy(y,b,16);hash(x,y,w);
  memcpy(r,a,16);OP3("sha256h q0,q1,v2.4s",r,b,w);CK("sha256h",r,x,16);
  memcpy(r,b,16);OP3("sha256h2 q0,q1,v2.4s",r,a,w);CK("sha256h2",r,y,16);
  memcpy(x,a,16);memcpy(y,a,16);hash(x,y,a);memcpy(r,a,16);OP3("sha256h q0,q0,v0.4s",r,b,w);CK("sha256h same",r,x,16);
  uint32_t v[8];memcpy(v,a,16);memcpy(v+4,b,16);for(int e=0;e<4;e++)x[e]=v[e]+(ror(v[e+1],7)^ror(v[e+1],18)^v[e+1]>>3);
  memcpy(r,a,16);OP3("sha256su0 v0.4s,v1.4s",r,b,w);CK("sha256su0",r,x,16);
  uint32_t t[4]={b[1],b[2],b[3],w[0]};for(int e=0;e<4;e++){uint32_t z=e<2?w[e+2]:x[e-2];x[e]=a[e]+t[e]+(ror(z,17)^ror(z,19)^z>>10);}
  memcpy(r,a,16);OP3("sha256su1 v0.4s,v1.4s,v2.4s",r,b,w);CK("sha256su1",r,x,16);
  uint8_t p[16],n8[16],m8[16],g[16];memcpy(n8,b,16);memcpy(m8,w,16);
  for(int e=0;e<8;e++){p[e]=n8[2*e]>n8[2*e+1]?n8[2*e]:n8[2*e+1];p[8+e]=m8[2*e]>m8[2*e+1]?m8[2*e]:m8[2*e+1];}
  OP3("umaxp v0.16b,v1.16b,v2.16b",g,b,w);CK("umaxp16",g,p,16);
  memmove(p+4,p+8,4);memset(p+8,0,8);OP3("umaxp v0.8b,v1.8b,v2.8b",g,b,w);CK("umaxp8",g,p,16);
 }
 _Alignas(16) uint8_t m[600];for(int j=0;j<600;j++)m[j]=(uint8_t)rnd();
#define L(ins,o,T,E) do{uint64_t r=~0ull;T v;memcpy(&v,m+300+(o),sizeof v);uint64_t e=(uint64_t)(E)v;__asm__ volatile(".arch armv8.4-a\n" ins :"=r"(r):"r"(m+300));if(sizeof(E)==4)e=(uint32_t)e;CK(ins,&r,&e,8);}while(0)
 L("ldapurb %w0,[%1,#-253]",-253,uint8_t,uint64_t);L("ldapurh %w0,[%1,#6]",6,uint16_t,uint64_t);L("ldapur %w0,[%1,#-256]",-256,uint32_t,uint64_t);L("ldapur %0,[%1,#248]",248,uint64_t,uint64_t);
 L("ldapursb %w0,[%1,#5]",5,int8_t,int32_t);L("ldapursb %0,[%1,#7]",7,int8_t,int64_t);L("ldapursh %w0,[%1,#-2]",-2,int16_t,int32_t);L("ldapursh %0,[%1,#-8]",-8,int16_t,int64_t);L("ldapursw %0,[%1,#12]",12,int32_t,int64_t);
#define W(ins,o,n) do{uint8_t c[600];uint64_t v=rnd();memcpy(c,m,600);memcpy(c+300+(o),&v,n);__asm__ volatile(".arch armv8.4-a\n" ins ::"r"(v),"r"(m+300):"memory");CK(ins,m,c,600);}while(0)
 for(int j=0;j<50;j++){W("stlurb %w0,[%1,#-255]",-255,1);W("stlurh %w0,[%1,#10]",10,2);W("stlur %w0,[%1,#-4]",-4,4);W("stlur %0,[%1,#36]",36,8);}
 { uint64_t c=300;__asm__ volatile(".arch armv8.4-a\nstlur xzr,[%0,#4]"::"r"(m+c):"memory");uint64_t z=0;CK("stlur xzr",m+304,&z,8); }
 puts(bad?"FAILED":"direct instructions: all right");return bad!=0;}

// What an ARM program is told it can do must be right: every ability named by sysctl is run on random numbers and calculated a second way.
#include <arm_neon.h>
#include <arm_acle.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <sys/sysctl.h>
#include <sys/utsname.h>
#include <mach/mach.h>
static int bad;static uint64_t z=88172645463325252ull;static uint64_t rnd(void){z^=z<<13;z^=z>>7;z^=z<<17;return z;}
#define CHECK(w,c) do{if(!(c)){if(bad++<20)printf("wrong: %s\n",w);}}while(0)
static int same(double a,double b){return a==b||(a!=a&&b!=b);}
static uint64_t rol(uint64_t v,int n){return n?v<<n|v>>(64-n):v;}
int main(int c,char**v){
 const char*n[]={"arm.AdvSIMD","neon_fp16","neon_hpfp","arm.AdvSIMD_HPFPCvt","arm.FEAT_FP16","armv8_2_fhm","arm.FEAT_FHM","armv8_3_compnum","arm.FEAT_FCMA","arm.FEAT_JSCVT","arm.FEAT_FRINTTS","armv8_2_sha3","arm.FEAT_SHA3"};
 for(int k=0;k<sizeof n/sizeof*n;k++){char s[64];int o=0;size_t l=4;snprintf(s,64,"hw.optional.%s",n[k]);if(sysctlbyname(s,&o,&l,0,0)||o!=1){printf("not told: %s\n",s);bad++;}}
 for(int r=0;r<200000;r++){
  __fp16 a[8],b[8],d[8],q[8];for(int i=0;i<8;i++){a[i]=(int)(rnd()%4001-2000)/64.f;b[i]=(int)(rnd()%2001-1000)/32.f;d[i]=(int)(rnd()%2001-1000)/16.f;}
  float16x8_t A=vld1q_f16(a),B=vld1q_f16(b),D=vld1q_f16(d);
  vst1q_f16(q,vaddq_f16(A,B));for(int i=0;i<8;i++)CHECK("fp16 add",same(q[i],(__fp16)((double)a[i]+b[i])));
  vst1q_f16(q,vmulq_f16(A,B));for(int i=0;i<8;i++)CHECK("fp16 mul",same(q[i],(__fp16)((double)a[i]*b[i])));
  vst1q_f16(q,vfmaq_f16(D,A,B));for(int i=0;i<8;i++)CHECK("fp16 fma",same(q[i],(__fp16)((double)a[i]*b[i]+d[i])));
  vst1q_f16(q,vmaxq_f16(A,B));for(int i=0;i<8;i++)CHECK("fp16 max",same(q[i],a[i]>b[i]?a[i]:b[i]));
  vst1q_f16(q,vrndnq_f16(A));for(int i=0;i<8;i++)CHECK("fp16 round",same(q[i],rint(a[i])));
  float w[4],e[4]={(float)d[0],(float)d[1],(float)d[2],(float)d[3]},f[4]={(float)a[0],(float)a[1],(float)b[2],(float)b[3]};
  vst1q_f32(w,vfmlalq_low_f16(vld1q_f32(e),A,B));for(int i=0;i<4;i++)CHECK("fmlal",same(w[i],(float)(e[i]+(double)a[i]*b[i])));
  vst1q_f32(w,vfmlslq_high_f16(vld1q_f32(e),A,B));for(int i=0;i<4;i++)CHECK("fmlsl2",same(w[i],(float)(e[i]-(double)a[i+4]*b[i+4])));
  vst1q_f32(w,vcmlaq_rot90_f32(vcmlaq_f32(vdupq_n_f32(0),vld1q_f32(e),vld1q_f32(f)),vld1q_f32(e),vld1q_f32(f)));
  for(int i=0;i<4;i+=2){CHECK("fcmla real",same(w[i],(float)((double)e[i]*f[i]-(double)e[i+1]*f[i+1])));CHECK("fcmla imag",same(w[i+1],(float)((double)e[i]*f[i+1]+(double)e[i+1]*f[i])));}
  vst1q_f32(w,vcaddq_rot90_f32(vld1q_f32(e),vld1q_f32(f)));for(int i=0;i<4;i+=2)CHECK("fcadd",same(w[i],e[i]-f[i+1])&&same(w[i+1],e[i+1]+f[i]));
  double x=ldexp((double)(int64_t)rnd(),(int)(rnd()%80)-70);double m=fmod(trunc(x),4294967296.0);if(m<0)m+=4294967296.0;CHECK("fjcvtzs",(uint32_t)__jcvt(x)==(uint32_t)(uint64_t)m);
  float y[4];for(int i=0;i<4;i++)y[i]=(float)ldexp((double)(int32_t)rnd(),(int)(rnd()%24)-16);vst1q_f32(w,vrnd32zq_f32(vld1q_f32(y)));for(int i=0;i<4;i++){float o=truncf(y[i]);if(!(o>=-2147483648.f&&o<2147483648.f))o=-2147483648.f;CHECK("frint32z",same(w[i],o));}
  uint64_t g[2]={rnd(),rnd()},h[2]={rnd(),rnd()},k[2]={rnd(),rnd()},o[2];uint64x2_t G=vld1q_u64(g),H=vld1q_u64(h),K=vld1q_u64(k);
  vst1q_u64(o,veor3q_u64(G,H,K));CHECK("eor3",o[0]==(g[0]^h[0]^k[0])&&o[1]==(g[1]^h[1]^k[1]));vst1q_u64(o,vbcaxq_u64(G,H,K));CHECK("bcax",o[0]==(g[0]^(h[0]&~k[0]))&&o[1]==(g[1]^(h[1]&~k[1])));
  vst1q_u64(o,vrax1q_u64(G,H));CHECK("rax1",o[0]==(g[0]^rol(h[0],1))&&o[1]==(g[1]^rol(h[1],1)));vst1q_u64(o,vxarq_u64(G,H,13));CHECK("xar",o[0]==rol(g[0]^h[0],51)&&o[1]==rol(g[1]^h[1],51));
 }
 // the architecture it is told: this program is not macOS's own
 struct utsname u;uname(&u);char s[32]={0};size_t l=sizeof s;sysctlbyname("hw.machine",s,&l,0,0);int t=0,o=0,tr=9;l=4;sysctlbyname("hw.cputype",&t,&l,0,0);l=4;sysctlbyname("hw.optional.arm64",&o,&l,0,0);l=4;sysctlbyname("sysctl.proc_translated",&tr,&l,0,0);
 int mib[8];size_t ml=8;int o2=0;l=4;if(sysctlnametomib("hw.optional.arm64",mib,&ml)||sysctl(mib,(u_int)ml,&o2,&l,0,0))o2=-1;
 host_basic_info_data_t hi;mach_msg_type_number_t cn=HOST_BASIC_INFO_COUNT;host_info(mach_host_self(),HOST_BASIC_INFO,(host_info_t)&hi,&cn);
 printf("told: %s %s %x %d %d %x translated %d\n",u.machine,s,t,o,o2,hi.cpu_type,tr);puts(bad?"WRONG":"all right");return bad!=0;}

/* tests/small_calls.c: every kind of function the translator calls the short way (hao/generated_code.py leaf_name), many values. Part of tests/test_fused.py. */
#include <errno.h>
#include <math.h>
#include <os/lock.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <malloc/malloc.h>
#include <mach/mach_time.h>
static uint64_t mix(uint64_t h,uint64_t v){return (h^v)*0x100000001b3ull;}
static uint64_t d(double x){uint64_t v;if(x!=x)return 1;memcpy(&v,&x,8);return v;}
static uint64_t f(float x){uint32_t v;if(x!=x)return 1;memcpy(&v,&x,4);return v;}
static const double in[]={0,-0.,1,-1,.5,-2.5,3.75,1e-300,1e300,INFINITY,NAN,710,-750,1e-9,123456.789,2.5};
#define N (sizeof in/sizeof *in)
#define D1(n) {double(*volatile p)(double)=n;float(*volatile q)(float)=n##f;uint64_t h=1;for(int i=0;i<N;i++)h=mix(mix(h,d(p(in[i]))),f(q((float)in[i])));printf(#n" %llx\n",h);}
#define D2(n) {double(*volatile p)(double,double)=n;float(*volatile q)(float,float)=n##f;uint64_t h=1;for(int i=0;i<N;i++)for(int j=0;j<N;j++)h=mix(mix(h,d(p(in[i],in[j]))),f(q((float)in[i],(float)in[j])));printf(#n" %llx\n",h);}
static volatile int signals;static void on(int s){char b[32];signals+=(int)strlen(strcpy(b,"x"));errno=99;}
static os_unfair_lock ul=OS_UNFAIR_LOCK_INIT;static pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER;static pthread_rwlock_t rw=PTHREAD_RWLOCK_INITIALIZER;static long shared[3];static pthread_key_t key;
/* The signal stays out of the read-write lock: Apple's pthread.kext loses a wake-up there when a handler takes 50 us or more; a pure Intel program hangs too (STATUS.md, 2026-12-24). */
static void*work(void*a){long bad=0;sigset_t alarm_only,before;sigemptyset(&alarm_only);sigaddset(&alarm_only,SIGALRM);pthread_setspecific(key,a);for(int i=0;i<60000;i++){os_unfair_lock_lock(&ul);shared[0]++;os_unfair_lock_unlock(&ul);pthread_mutex_lock(&mu);shared[1]++;pthread_mutex_unlock(&mu);pthread_sigmask(SIG_BLOCK,&alarm_only,&before);pthread_rwlock_wrlock(&rw);shared[2]++;pthread_rwlock_unlock(&rw);pthread_sigmask(SIG_SETMASK,&before,0);
    size_t n=1+i%700;char*p=malloc(n);memset(p,i,n);p=realloc(p,n+50);bad+=p[n-1]!=(char)i||malloc_size(p)<n+50;free(p);errno=i;bad+=errno!=i&&errno!=99;bad+=pthread_getspecific(key)!=a;}return(void*)bad;}
int main(void){
    D1(sin)D1(cos)D1(tan)D1(asin)D1(acos)D1(atan)D1(sinh)D1(cosh)D1(tanh)D1(exp)D1(exp2)D1(expm1)D1(log)D1(log2)D1(log10)D1(log1p)D1(sqrt)D1(cbrt)D1(erf)D1(floor)D1(ceil)D1(round)D1(trunc)D1(rint)D1(nearbyint)
    D2(atan2)D2(pow)D2(fmod)D2(hypot)D2(fmin)D2(fmax)
    {uint64_t h=1;for(int i=0;i<N;i++){double w=0;float g=0;int e=0,k=0;if(in[i]!=in[i])continue;h=mix(h,d(modf(in[i],&w)));h=mix(h,d(w));h=mix(h,f(modff((float)in[i],&g)));h=mix(h,f(g));if(isfinite(in[i])){h=mix(h,d(frexp(in[i],&e)));h=mix(h,e);h=mix(h,f(frexpf((float)(i*.3),&k)));h=mix(h,k);}h=mix(h,d(ldexp(in[i],i-5)));h=mix(h,f(ldexpf((float)in[i],5-i)));if(fabs(in[i])<1e9){h=mix(h,lround(in[i]));h=mix(h,llround(in[i]));h=mix(h,lrint(in[i]));h=mix(h,lroundf((float)in[i]));h=mix(h,llroundf((float)in[i]));h=mix(h,lrintf((float)in[i]));}}printf("parts %llx\n",h);}
    static const char*const s[]={"","a","abc","abd","ABC","hello world, this is a longer line than sixteen","hello world, this is a longer line than sixteeN"," \t-42xyz","0x1fz","9223372036854775808","1.5e3q","-inf","\xff\xfe"};
#define S (sizeof s/sizeof *s)
#define OUT(name,expr) {uint64_t h=1;for(int i=0;i<S;i++)for(int j=0;j<S;j++){const char*a=s[i],*b=s[j];char t[200];memset(t,7,200);h=mix(h,(uint64_t)(expr));for(int k=0;k<200;k++)h=mix(h,t[k]);}printf(name" %llx\n",h);}
#define SG(x) ((x)>0?1:(x)<0?-1:0)
    OUT("strlen",strlen(a)) OUT("strnlen",strnlen(a,j)) OUT("strcmp",SG(strcmp(a,b))) OUT("strncmp",SG(strncmp(a,b,3))) OUT("strcasecmp",SG(strcasecmp(a,b))) OUT("strncasecmp",SG(strncasecmp(a,b,40))) OUT("strchr",strchr(a,b[0])?strchr(a,b[0])-a:-1) OUT("strrchr",strrchr(a,'l')?strrchr(a,'l')-a:-1)
    OUT("strstr",strstr(a,b)?strstr(a,b)-a:-1) OUT("strspn",strspn(a,"abc h")) OUT("strcspn",strcspn(a,"lz")) OUT("strpbrk",strpbrk(a,"lz")?strpbrk(a,"lz")-a:-1) OUT("strcpy",strcpy(t,a)-t) OUT("stpcpy",stpcpy(t,a)-t) OUT("strncpy",strncpy(t,a,j*9)-t) OUT("strlcpy",strlcpy(t,a,j+1)) OUT("strcat",strcat(strcpy(t,a),b)-t) OUT("strncat",strncat(strcpy(t,a),b,5)-t) OUT("strlcat",(strcpy(t,a),strlcat(t,b,60)))
    OUT("atoi",atoi(i==9?"5":a)) OUT("atol",atol(i==9?"6":a)) OUT("atoll",atoll(i==9?"7":a)) OUT("strtol",({char*e;long r=strtol(a,&e,j<2?0:j>9?10:j+1);r*7+(e-a);})) OUT("strtoul",({char*e;unsigned long r=strtoul(a,&e,0);r*7+(e-a);})) OUT("strtoll",strtoll(a,0,16)) OUT("strtoull",strtoull(a,0,10)) OUT("strtod",({char*e;double r=strtod(a,&e);d(r)+(e-a);})) OUT("strtof",({char*e;float r=strtof(a,&e);f(r)+(e-a);}))
    OUT("memcpy",memcpy(t+i,b,strlen(b))-(void*)t) OUT("memmove",memmove(t+j,t,50)-(void*)t) OUT("memset",memset(t+i,j*31,j*11)-(void*)t) OUT("memcmp",SG(memcmp(a,b,1))) OUT("memchr",memchr(a,'e',strlen(a))?memchr(a,'e',strlen(a))-(void*)a:-1) OUT("memmem",memmem(a,strlen(a),"wor",3)?memmem(a,strlen(a),"wor",3)-(void*)a:-1) OUT("bzero",(bzero(t,j*3),0)) OUT("bcmp",bcmp(a,b,1)!=0) OUT("bcopy",(bcopy(b,t,strlen(b)),0))
    OUT("pattern4",(memset_pattern4(t,"wxyz",j*7),0)) OUT("pattern8",(memset_pattern8(t,"stuvwxyz",j*7),0)) OUT("pattern16",(memset_pattern16(t,"klmnopqrstuvwxyz",j*7),0)) OUT("calloc",({char*p=calloc(i+1,j+1);int z=0;for(int k=0;k<(i+1)*(j+1);k++)z|=p[k];free(p);z;})) OUT("memalign",({void*p=0;int r=posix_memalign(&p,64,i*j+1);r=r*2+((uintptr_t)p%64!=0);free(p);r;}))
    printf("wcslen %zu\n",wcslen(L"twelve chars"));uint64_t t0=mach_absolute_time(),c0=mach_continuous_time(),n0=clock_gettime_nsec_np(CLOCK_MONOTONIC);printf("clocks %d %d %d\n",mach_absolute_time()>=t0,mach_continuous_time()>=c0,clock_gettime_nsec_np(CLOCK_MONOTONIC)>=n0);
    printf("self %d %d\n",pthread_equal(pthread_self(),pthread_self()),getpid()>1);
    pthread_key_create(&key,0);signal(SIGALRM,on);struct itimerval v={{0,500},{0,500}};setitimer(ITIMER_REAL,&v,0);pthread_t p[4];long bad=0;for(long i=0;i<4;i++)pthread_create(&p[i],0,work,(void*)(i+1));for(int i=0;i<4;i++){void*r;pthread_join(p[i],&r);bad+=(long)r;}
    memset(&v,0,sizeof v);setitimer(ITIMER_REAL,&v,0);printf("threads %ld %ld %ld bad %ld signals %d\n",shared[0],shared[1],shared[2],bad,signals>10);
}

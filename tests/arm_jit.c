// Programs that write ARM code while they run (browsers, Java, .NET, emulators) and catch their own faults: every way macOS offers.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <sys/wait.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/thread_state.h>
#include <libkern/OSCacheControl.h>
#include <stdatomic.h>
typedef int(*fn)(int);
static int bad;
#define CHECK(w,c) do{int _o=(c);printf("%s %s\n",_o?"ok   ":"WRONG",w);fflush(stdout);bad+=!_o;}while(0)
static void add(uint32_t*p,int n){p[0]=0x11000000|(uint32_t)n<<10;p[1]=0xd65f03c0;}      // add w0,w0,#n ; ret
static void mv(uint32_t*p,int n){p[0]=0x52800000|(uint32_t)n<<5;p[1]=0xd65f03c0;}         // mov w0,#n ; ret
static uint32_t*page(int prot,int fl){void*p=mmap(0,1<<16,prot,MAP_PRIVATE|MAP_ANON|fl,-1,0);return p==MAP_FAILED?0:p;}
static uint32_t*J;static atomic_int stop,wrong;
static void*writer(void*a){int k=(int)(intptr_t)a;uint32_t*p=J+1024*k;for(int i=1;i<3000;i++){pthread_jit_write_protect_np(0);add(p,i&2047);pthread_jit_write_protect_np(1);sys_icache_invalidate(p,8);if(((fn)p)(1)!=1+(i&2047))wrong++;}return 0;}
static void*runner(void*a){fn f=(fn)a;while(!stop){int r=f(0);if(r!=5&&r!=9)wrong++;}return 0;}
static sigjmp_buf env;static volatile int seen;static void*volatile where;
static void jump(int s,siginfo_t*i,void*u){seen=s;where=i->si_addr;siglongjmp(env,1);}
static void repair(int s,siginfo_t*i,void*c){ucontext_t*u=c;seen=s;where=i->si_addr;u->uc_mcontext->__ss.__x[0]=4242;u->uc_mcontext->__ss.__pc+=4;}      // V8, Java, wasm: step over and give a value
static void redirect(int s,siginfo_t*i,void*c){ucontext_t*u=c;seen=s;extern void landing(void);u->uc_mcontext->__ss.__x[1]=u->uc_mcontext->__ss.__pc;u->uc_mcontext->__ss.__pc=(uint64_t)landing;}
__asm__(".text\n.p2align 2\n.globl _landing\n_landing: mov w0,#77\n ret\n.globl _load\n_load: ldr x0,[x0]\n ret\n.globl _loadd\n_loadd: ldr d0,[x0]\n fmov x0,d0\n ret\n.globl _udf\n_udf: udf #7\n ret\n.globl _brk\n_brk: brk #0x42\n ret\n");
long load(void*),loadd(void*);int udf(int),brk_(int)__asm__("_brk");
static void act(int s,void(*h)(int,siginfo_t*,void*)){struct sigaction a={0};a.sa_sigaction=h;a.sa_flags=SA_SIGINFO|SA_ONSTACK;sigaction(s,&a,0);}
static void*spin(void*a){atomic_long*n=a;while(!stop)(*n)++;return 0;}
static volatile int usr;static void*volatile pcs;static void tick(int s,siginfo_t*i,void*c){usr++;pcs=(void*)((ucontext_t*)c)->uc_mcontext->__ss.__pc;}
int main(void){
 uint32_t*p=page(PROT_READ|PROT_WRITE,0);add(p,3);mprotect(p,1<<16,PROT_READ|PROT_EXEC);sys_icache_invalidate(p,8);CHECK("written, then made code",((fn)p)(4)==7);
 mprotect(p,1<<16,PROT_READ|PROT_WRITE);add(p,30);mprotect(p,1<<16,PROT_READ|PROT_EXEC);sys_icache_invalidate(p,8);CHECK("changed by mprotect and back",((fn)p)(4)==34);
 J=page(PROT_READ|PROT_WRITE|PROT_EXEC,MAP_JIT);CHECK("MAP_JIT there",J!=0);if(J){pthread_jit_write_protect_np(0);add(J,100);pthread_jit_write_protect_np(1);sys_icache_invalidate(J,8);CHECK("MAP_JIT runs",((fn)J)(1)==101);
  pthread_t t[6];for(int k=0;k<6;k++)pthread_create(&t[k],0,writer,(void*)(intptr_t)(k+1));for(int k=0;k<6;k++)pthread_join(t[k],0);CHECK("6 threads write and run",wrong==0);
  uint32_t*q=J+9*1024;pthread_jit_write_protect_np(0);mv(q,5);pthread_jit_write_protect_np(1);sys_icache_invalidate(q,8);pthread_t r[3];for(int k=0;k<3;k++)pthread_create(&r[k],0,runner,q);
  for(int i=0;i<2000;i++){pthread_jit_write_protect_np(0);__atomic_store_n(q,0x52800000u|(i&1?5u:9u)<<5,__ATOMIC_RELEASE);pthread_jit_write_protect_np(1);sys_icache_invalidate(q,4);if(((fn)q)(0)!=(i&1?5:9))wrong++;}
  stop=1;for(int k=0;k<3;k++)pthread_join(r[k],0);CHECK("patched while others run it",wrong==0);stop=0;
  // chained calls out of written code: bl/blr/tail jumps
  uint32_t*c=J+10*1024;pthread_jit_write_protect_np(0);c[0]=0xa9bf7bfd;c[1]=0x94000003;c[2]=0xa8c17bfd;c[3]=0xd65f03c0;add(c+4,8);pthread_jit_write_protect_np(1);sys_icache_invalidate(c,32);CHECK("call inside written code",((fn)c)(1)==9);}
 mach_vm_address_t a=0,w=0;mach_vm_allocate(mach_task_self(),&a,1<<16,VM_FLAGS_ANYWHERE);vm_prot_t cu,mx;kern_return_t k=mach_vm_remap(mach_task_self(),&w,1<<16,0,VM_FLAGS_ANYWHERE,mach_task_self(),a,0,&cu,&mx,VM_INHERIT_NONE);
 add((uint32_t*)w,11);k|=mprotect((void*)a,1<<16,PROT_READ|PROT_EXEC);sys_icache_invalidate((void*)a,8);CHECK("two views of one page",!k&&((fn)a)(1)==12);add((uint32_t*)w,12);sys_icache_invalidate((void*)a,8);CHECK("two views, changed",((fn)a)(1)==13);
 char name[]="/tmp/armjitXXXXXX";int fd=mkstemp(name);unlink(name);uint32_t b[1024]={0};add(b,21);write(fd,b,4096);ftruncate(fd,16384);uint32_t*m=mmap(0,16384,PROT_READ|PROT_EXEC,MAP_PRIVATE,fd,0);CHECK("code out of a file",m!=MAP_FAILED&&((fn)m)(1)==22);
 if(getenv("BLADE_FREED"))munmap(p,1<<16);uint32_t*z=mmap(p,1<<16,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0);mv(z,66);mprotect(z,1<<16,PROT_READ|PROT_EXEC);sys_icache_invalidate(z,8);CHECK("new code at an old address",((fn)z)(1)==66);
 // faults
 stack_t s={.ss_sp=malloc(SIGSTKSZ*4),.ss_size=SIGSTKSZ*4};sigaltstack(&s,0);char*g=(char*)page(PROT_NONE,0);
 act(SIGSEGV,jump);act(SIGBUS,jump);if(!sigsetjmp(env,1)){load(g+24);CHECK("fault caught",0);}else CHECK("fault caught, right address",where==g+24);
 if(!sigsetjmp(env,1)){*(volatile int*)16=1;CHECK("null",0);}else CHECK("null pointer caught",where==(void*)16&&seen==SIGSEGV);
 act(SIGSEGV,repair);act(SIGBUS,repair);CHECK("fault stepped over with a value",load(g+8)==4242&&where==g+8);CHECK("fault of a vector register",(loadd(g+16),where==g+16));
 act(SIGILL,repair);seen=0;CHECK("unknown instruction stepped over",udf(1)==4242&&seen==SIGILL);act(SIGTRAP,repair);seen=0;CHECK("brk stepped over",brk_(1)==4242&&seen==SIGTRAP);
 act(SIGSEGV,redirect);act(SIGBUS,redirect);CHECK("fault sent to another place",load(g)==77);
 if(J){act(SIGSEGV,repair);act(SIGBUS,repair);uint32_t*q=J+11*1024;pthread_jit_write_protect_np(0);q[0]=0xf9400000;q[1]=0xd65f03c0;pthread_jit_write_protect_np(1);sys_icache_invalidate(q,8);CHECK("fault inside written code",((long(*)(void*))q)(g+32)==4242&&where==g+32);}
 // a busy thread is interrupted (Go, Java, .NET do it all the time) and looked at from outside
 atomic_long n=0;pthread_t t;act(SIGUSR1,tick);stop=0;pthread_create(&t,0,spin,&n);for(int i=0;i<200;i++){pthread_kill(t,SIGUSR1);usleep(100);}usleep(1000);CHECK("busy thread interrupted",usr>50);CHECK("its place is in this program",(char*)pcs>(char*)spin-65536&&(char*)pcs<(char*)spin+65536);
 thread_act_t h=pthread_mach_thread_np(t);int good=0;for(int i=0;i<50;i++){if(thread_suspend(h))break;arm_thread_state64_t st;mach_msg_type_number_t c=ARM_THREAD_STATE64_COUNT;kern_return_t e=thread_get_state(h,ARM_THREAD_STATE64,(thread_state_t)&st,&c);long was=n;usleep(50);if(!e&&n==was&&st.__sp>4096&&(char*)st.__pc>(char*)spin-65536&&(char*)st.__pc<(char*)spin+65536)good++;thread_resume(h);usleep(100);}
 CHECK("thread stopped and read",good==50);if(good!=50)printf("   %d of 50\n",good);stop=1;pthread_join(t,0);
 pid_t c=fork();if(!c){_exit(J?((fn)J)(1)==101&&((fn)z)(0)==66?33:1:33);}int o;waitpid(c,&o,0);CHECK("written code after fork",WIFEXITED(o)&&WEXITSTATUS(o)==33);
 puts(bad?"NOT ALL":"all right");return bad!=0;}

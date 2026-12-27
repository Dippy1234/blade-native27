// Things a program from elsewhere may do on a Mac, but one of Apple's own may not (it is ended with EXC_GUARD). Each is tried in a child. Same source for Intel and ARM.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/exception.h>
#include <servers/bootstrap.h>
#if defined(__arm64__)
#define STATE ARM_THREAD_STATE64
#define COUNT ARM_THREAD_STATE64_COUNT
typedef arm_thread_state64_t state;
#else
#define STATE x86_THREAD_STATE64
#define COUNT x86_THREAD_STATE64_COUNT
typedef x86_thread_state64_t state;
#endif
#define T mach_task_self()
static mach_port_t port(void){mach_port_t p=0;mach_port_allocate(T,MACH_PORT_RIGHT_RECEIVE,&p);mach_port_insert_right(T,p,p,MACH_MSG_TYPE_MAKE_SEND);return p;}
static int fixed_free(void){char*p=mmap(0,1<<20,3,MAP_PRIVATE|MAP_ANON,-1,0);munmap(p,1<<20);char*q=mmap(p,65536,3,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0);if(q!=p)return 1;q[9]=1;return 0;}
static int free_twice(void){mach_vm_address_t a=0;mach_vm_allocate(T,&a,65536,VM_FLAGS_ANYWHERE);mach_vm_deallocate(T,a,65536);return mach_vm_deallocate(T,a,65536);}
static int exc_default(void){return task_set_exception_ports(T,EXC_MASK_BAD_ACCESS|EXC_MASK_BAD_INSTRUCTION|EXC_MASK_ARITHMETIC,port(),EXCEPTION_DEFAULT|MACH_EXCEPTION_CODES,THREAD_STATE_NONE);}
static int exc_state(void){return task_set_exception_ports(T,EXC_MASK_BAD_ACCESS,port(),EXCEPTION_STATE|MACH_EXCEPTION_CODES,STATE);}
static int exc_ident(void){return task_set_exception_ports(T,EXC_MASK_CRASH|EXC_MASK_RESOURCE|EXC_MASK_GUARD,port(),EXCEPTION_STATE_IDENTITY|MACH_EXCEPTION_CODES,STATE);}
static int exc_thread(void){return thread_set_exception_ports(mach_thread_self(),EXC_MASK_BAD_ACCESS|EXC_MASK_BREAKPOINT,port(),EXCEPTION_STATE_IDENTITY|MACH_EXCEPTION_CODES,STATE);}
static int exc_swap(void){exception_mask_t m[EXC_TYPES_COUNT];mach_port_t p[EXC_TYPES_COUNT];exception_behavior_t b[EXC_TYPES_COUNT];thread_state_flavor_t f[EXC_TYPES_COUNT];mach_msg_type_number_t n=EXC_TYPES_COUNT;return task_swap_exception_ports(T,EXC_MASK_CRASH,port(),EXCEPTION_DEFAULT|MACH_EXCEPTION_CODES,THREAD_STATE_NONE,m,&n,p,b,f);}
static volatile int go;static void*idle(void*a){while(!go);return 0;}
static int set_state(void){pthread_t t;pthread_create(&t,0,idle,0);usleep(3000);thread_act_t h=pthread_mach_thread_np(t);thread_suspend(h);state s;mach_msg_type_number_t n=COUNT;int k=thread_get_state(h,STATE,(thread_state_t)&s,&n);if(!k)k=thread_set_state(h,STATE,(thread_state_t)&s,n);thread_resume(h);go=1;pthread_join(t,0);return k;}
static int drop_self(void){for(int i=0;i<3;i++)mach_port_deallocate(T,mach_thread_self());return 0;}
static int drop_task(void){mach_port_deallocate(T,mach_task_self());return 0;}
static int drop_wrong(void){mach_port_deallocate(T,0x123403);return 0;}
static int two_replies(void){                               // a plain port used for answers, as old message code does
 mach_port_t s=port(),r=port();struct{mach_msg_header_t h;char b[64];}m={0};m.h.msgh_bits=MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND,MACH_MSG_TYPE_MAKE_SEND_ONCE);m.h.msgh_remote_port=s;m.h.msgh_local_port=r;m.h.msgh_size=sizeof m.h;
 int k=mach_msg(&m.h,MACH_SEND_MSG|MACH_SEND_TIMEOUT,sizeof m.h,0,0,100,0);if(k)return k;return mach_msg(&m.h,MACH_RCV_MSG|MACH_RCV_TIMEOUT,0,sizeof m,s,100,0);}
static int bootstrap(void){mach_port_t p=0;char n[64];snprintf(n,64,"local.blade.test.%d",getpid());int k=bootstrap_check_in(bootstrap_port,n,&p);return k==0||k==1100?0:k;}
static int old_register(void){char n[64];snprintf(n,64,"local.blade.reg.%d",getpid());
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
 int k=bootstrap_register(bootstrap_port,n,port());return k==0||k==1100?0:k;}
static int suspend_self_task(void){return thread_policy_set(mach_thread_self(),THREAD_AFFINITY_POLICY,(thread_policy_t)&(int){1},1)&0;}
static int guard_get(void){task_exc_guard_behavior_t b=0;int k=task_get_exc_guard_behavior(T,&b);if(b)printf("(strict %x) ",b);return k;}
static int bad_name(void){return mach_port_mod_refs(T,0x55667703,MACH_PORT_RIGHT_SEND,-1)&0;}
static int move_thread(void){mach_port_t s=port();struct{mach_msg_header_t h;mach_msg_body_t b;mach_msg_port_descriptor_t d;char x[64];}m={0};m.h.msgh_bits=MACH_MSGH_BITS_COMPLEX|MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND,0);m.h.msgh_remote_port=s;m.h.msgh_size=sizeof m-64;m.b.msgh_descriptor_count=1;m.d.name=mach_thread_self();m.d.disposition=MACH_MSG_TYPE_COPY_SEND;m.d.type=MACH_MSG_PORT_DESCRIPTOR;int k=mach_msg(&m.h,MACH_SEND_MSG|MACH_SEND_TIMEOUT,m.h.msgh_size,0,0,100,0);return k==0?0:k;}
#define E(f) {#f,f}
int main(void){struct{const char*n;int(*f)(void);}t[]={E(guard_get),E(fixed_free),E(free_twice),E(exc_default),E(exc_state),E(exc_ident),E(exc_thread),E(exc_swap),E(set_state),E(drop_self),E(drop_task),E(drop_wrong),E(bad_name),E(two_replies),E(bootstrap),E(old_register),E(move_thread),E(suspend_self_task)};
 int bad=0;setvbuf(stdout,0,_IONBF,0);for(int i=0;i<sizeof t/sizeof*t;i++){printf("%-18s ",t[i].n);pid_t c=fork();if(!c){int k=t[i].f();printf("%s %x\n",k?"error":"ok",k);_exit(k!=0);}int s;waitpid(c,&s,0);if(WIFSIGNALED(s))printf("ENDED by signal %d\n",WTERMSIG(s));bad+=s!=0;}
 printf("%d not allowed\n",bad);return bad!=0;}

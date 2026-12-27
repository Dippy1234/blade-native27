#include <signal.h>
#include <stdio.h>
#include <setjmp.h>
#include <sys/ucontext.h>
#include <string.h>
static sigjmp_buf j; static volatile unsigned long long at;
static void h(int s, siginfo_t *i, void *u){ucontext_t *c=u;at=c->uc_mcontext->__ss.__pc;siglongjmp(j,s);}
int main(void){struct sigaction a;memset(&a,0,sizeof a);a.sa_sigaction=h;a.sa_flags=SA_SIGINFO|SA_NODEFER;sigaction(SIGSEGV,&a,0);sigaction(SIGBUS,&a,0);
for(int k=0;k<6;k++){int r=sigsetjmp(j,1);if(!r){if(k>=4)((void(*)(void))(long)(k==4?0:16))();else if(k&1)__asm__ volatile("mov x16,#0\n blr x16":::"x16","x30");else __asm__ volatile("mov x16,#0\n br x16":::"x16");puts("came back");}
else printf("%d signal %d pc %llx\n",k,r,at);}return 0;}

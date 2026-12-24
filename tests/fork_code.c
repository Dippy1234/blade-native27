/* four threads make and rewrite code while the program copies itself 400 times */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <libkern/OSCacheControl.h>
static volatile int stop;static long wrong;
static void*work(void*a){uint32_t*p=mmap(0,65536,7,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);if(p==MAP_FAILED){perror("mmap");return 0;}
 for(uint32_t k=1;!stop;k++){uint32_t v=k&0xffff,o=(k%200)*16;pthread_jit_write_protect_np(0);p[o]=0x52800000|v<<5;p[o+1]=0xd65f03c0;pthread_jit_write_protect_np(1);sys_icache_invalidate(p+o,8);if(((uint32_t(*)(void))(p+o))()!=v)__atomic_add_fetch(&wrong,1,0);}return 0;}
int main(void){pthread_t t[4];for(int i=0;i<4;i++)pthread_create(t+i,0,work,0);usleep(200000);int bad=0,last=0;
 for(int i=0;i<400;i++){pid_t c=fork();if(!c)_exit(7);int s=0;waitpid(c,&s,0);if(!WIFEXITED(s)||WEXITSTATUS(s)!=7){bad++;last=s;}}
 stop=1;for(int i=0;i<4;i++)pthread_join(t[i],0);printf("400 copies, %d ended wrongly (last status %#x); %ld wrong answers\n",bad,last,wrong);return bad||wrong;}

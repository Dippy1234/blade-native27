/* The view hao takes of a program file (hao/generated_code.py, src/loader/macho.c): it must stay as it was, whatever happens to the file afterwards. */
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
static void*frozen(int fd,size_t len,int snap){void*m=mmap(0,len,PROT_READ,MAP_PRIVATE,fd,0);if(!snap)return m;
 mach_vm_address_t a=0;if(mach_vm_allocate(mach_task_self(),&a,len,VM_FLAGS_ANYWHERE))return 0;if(mach_vm_copy(mach_task_self(),(mach_vm_address_t)m,len,a))return 0;munmap(m,len);mprotect((void*)a,len,PROT_READ);return(void*)a;}
int main(void){int wrong=0;
 /* 1. does the view stay as it was? */
 for(int snap=1;snap<2;snap++)for(int touched=0;touched<2;touched++)for(int how=0;how<5;how++){char p[]="/private/tmp/blade-snapXXXXXX";int fd=mkstemp(p);size_t len=4<<20;char*b=malloc(len);memset(b,'A',len);write(fd,b,len);fsync(fd);
  char*m=frozen(fd,len,snap);long s=0;if(touched)for(size_t i=0;i<len;i+=4096)s+=m[i];memset(b,'B',len);
  if(how==0)pwrite(fd,b,len,0);if(how==1){int g=open(p,O_RDWR);fcntl(g,F_NOCACHE,1);pwrite(g,b,len,0);close(g);}
  if(how==2){char*w=mmap(0,len,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);memset(w,'B',len);msync(w,len,MS_SYNC);munmap(w,len);}
  if(how==3){msync(m,len,MS_INVALIDATE);pwrite(fd,b,len,0);fsync(fd);}
  if(how==4){char q[80];snprintf(q,80,"%s.n",p);int g=open(q,O_CREAT|O_RDWR,0600);write(g,b,len);close(g);rename(q,p);}
  size_t bad=0;for(size_t i=0;i<len;i+=4096)bad+=m[i]!='A';
  if(bad)wrong=1,printf("%s, %s, changed by %s: %zu of %zu pages changed\n",snap?"frozen view":"plain map",touched?"read before":"not read",(char*[]){"write","uncached write","shared map","write+sync","replacing the file"}[how],bad,len/4096);munmap(m,len);close(fd);unlink(p);free(b);}
 puts(wrong?"FAILED":"ok");return wrong;}

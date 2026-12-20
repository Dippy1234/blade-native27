// LD_PRELOAD shim for the diskless VM only: KVM hides the CPUID 15H clock leaf.
// Give the guest the Blade's own values (2/120, 38.4 MHz). The host is unchanged.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <linux/kvm.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
int ioctl(int fd,unsigned long request,...){
    static int (*real)(int,unsigned long,...);
    if(!real)real=(int(*)(int,unsigned long,...))dlsym(RTLD_NEXT,"ioctl");
    va_list ap;va_start(ap,request);
    void *arg=va_arg(ap,void*);
    va_end(ap);
    if(request!=KVM_SET_CPUID2)return real(fd,request,arg);
    struct kvm_cpuid2 *in=arg;
    struct kvm_cpuid2 *out=calloc(1,sizeof(*out)+(in->nent+1)*sizeof(out->entries[0]));
    memcpy(out,in,sizeof(*in)+in->nent*sizeof(in->entries[0]));
    unsigned i=0;
    while(i<out->nent&&out->entries[i].function!=0x15)i++;
    if(i==out->nent)out->nent++;
    out->entries[i]=(struct kvm_cpuid_entry2){.function=0x15,.eax=2,.ebx=120,.ecx=38400000};
    int result=real(fd,request,out);
    free(out);
    return result;
}

// rootprobe/cs4k.h on an ordinary file. cs4k FILE ARGUMENT CDHASH LIMIT: prints the SHA-256 of the checksums it gives, or "no".
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <stdbool.h>
#include <CommonCrypto/CommonDigest.h>
typedef CC_SHA256_CTX SHA256_CTX;
#define SHA256_Init CC_SHA256_Init
#define SHA256_Update(c,d,n) CC_SHA256_Update(c,d,(CC_LONG)(n))
#define SHA256_Final CC_SHA256_Final
typedef FILE *vnode_t;typedef char *caddr_t;
#define NULLVP NULL
#define VNODE_LOOKUP_NOFOLLOW 0
#define Z_WAITOK 0
#define UIO_READ 0
#define UIO_SYSSPACE 0
#define IO_UNIT 0
#define IO_NODELOCKED 0
#define vfs_context_kernel() 0
#define vfs_context_ucred(x) 0
#define vfs_context_proc(x) 0
static const char *file,*arg;static int open_files,blocks;
static bool PE_parse_boot_argn(const char *n,void *to,int size){if(!*arg)return false;strncpy(to,arg,size);return true;}
static int vnode_lookup(const char *n,int f,vnode_t *vp,int c){*vp=fopen(file,"rb");if(!*vp)return 2;open_files++;return 0;}
static void vnode_put(vnode_t v){open_files--;fclose(v);}
static bool vnode_isreg(vnode_t v){return true;}
static int vn_rdwr(int d,vnode_t v,caddr_t to,int n,off_t at,int s,int f,int cr,int *left,int p){fseeko(v,at,SEEK_SET);*left=n-(int)fread(to,1,n,v);return 0;}
static void *kalloc_data(size_t n,int f){blocks++;return malloc(n);}
static void kfree_data(void *p,size_t n){blocks--;free(p);}
#define printf(...) fprintf(stderr,__VA_ARGS__)
#include "../rootprobe/cs4k.h"
#undef printf
int main(int c,char **v){
    uint8_t cd[20];file=v[1];arg=v[2];for(int i=0;i<20;i++){unsigned x;sscanf(v[3]+2*i,"%2x",&x);cd[i]=x;}
    uint64_t limit=strtoull(v[4],0,0),n=(limit+4095)/4096*32;uint8_t *h=malloc(n),sum[32];
    bool good=blade_cs4k_load(cd,limit,32,h,n);
    if(open_files||blocks){puts("left open");return 1;}
    if(!good){puts("no");return 0;}
    CC_SHA256(h,(CC_LONG)n,sum);for(int i=0;i<32;i++)printf("%02x",sum[i]);puts("");free(h);
}

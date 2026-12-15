#include <assert.h>
#include "../efi/main.c"
static char output[1024];
static int n;
static U print(void *p,const W *s){
 assert(p==con);
 while(*s){assert(n<1023);output[n++]=*s++;}
 return 0;
}
static U buf[2200];
static int freed;
static U alloc(D t,U size,void **p){assert(t==2&&size<=sizeof(buf));*p=buf;return 0;}
static U release(void *p){assert(p);freed++;return 0;}
static U map(U *n,B *p,U *key,U *stride,D *ver){
 *key=1;*stride=48;*ver=1;*n=96;
 if(!p)return 0x8000000000000005ULL;
 buf[0]=7;buf[3]=1024;return 0;
}
static W *convert(void *p,B a,B b){assert(p&&!a&&!b);return L"USB/EFI";}
static U locate(Guid *id,void *reg,void **p){
 static Info info={0,2560,1440};
 static Mode mode={3,1,&info};
 static Gop g={0,0,0,&mode};
 static void *text[]={0,convert};
 assert(!reg);
 if(id->a==0x9042a9de)*p=&g;
 else *p=text;
 return 0;
}
static U handle(void *image,Guid *id,void **p){assert(image&&id->a==0xbc62157e);*p=buf;return 0;}
int main(void){
 Services s={.slot={[4]=map,[5]=alloc,[6]=release,[16]=handle,[37]=locate}};
 Console c={0,print};
 Config cfg={{0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0,0x80,0xc7,0x3c,0x88,0x81}},buf};
 System st={.out=&c,.boot=&s,.count=1,.config=&cfg};
 assert(!efi_main(buf,&st)&&freed==2);
 assert(__builtin_strstr(output,"Blade Native 27")&&__builtin_strstr(output,"2560x1440"));
 assert(__builtin_strstr(output,"descriptors 2  conventional MiB 4"));
 assert(__builtin_strstr(output,"ACPI present")&&__builtin_strstr(output,"USB/EFI"));
}

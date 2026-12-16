#include <assert.h>
#include <string.h>
#define BLADE_PREFLIGHT
#include "../efi/main.c"
static B buf[1024];
static U pos;
static int closes,missing,short_read;
static U seek(File*f,U n){(void)f;pos=n==~(U)0?sizeof(buf):n;return pos>sizeof(buf);}
static U tell(File*f,U*n){(void)f;*n=pos;return 0;}
static U readbuf(File*f,U*n,void*p){
 (void)f;assert(*n<=sizeof(buf)-pos);if(short_read)*n-=1;
 memcpy(p,buf+pos,*n);pos+=*n;return 0;
}
static U closefile(File*f){assert(f);closes++;return 0;}
static File file={.close=closefile,.seek=seek,.getpos=tell,.read=readbuf};
static U openfile(File*f,File**out,const W*name,U mode,U attr){
 assert(f&&mode==1&&!attr&&!memcmp(name,L"\\EFI\\BLADE27\\BootKC.kc",sizeof(L"\\EFI\\BLADE27\\BootKC.kc")));
 *out=&file;return missing;
}
static File root={.close=closefile,.open=openfile};
static U openroot(Filesystem*v,File**o){assert(v);*o=&root;return 0;}
static Filesystem fs={.root=openroot};
static Loaded image={.device=&fs};
static U handle(void*h,Guid*g,void**out){
 if(g->a==0x5b1b31a1){assert(h==&image);*out=&image;}
 else {assert(h==&fs&&g->a==0x964e5b22);*out=&fs;}
 return 0;
}
static void put(D off,D val){memcpy(buf+off,&val,4);}
int main(void){
 Services s={.slot={[16]=handle}};
 put(0,0xfeedfacf);put(4,0x1000007);put(12,12);put(16,1);put(20,56);
 put(32,0x80000035);put(36,56);put(48,128);put(56,32);
 memcpy(buf+64,"com.apple.kernel",17);
 memcpy(buf+128,buf,32);put(140,2);put(144,2);put(148,336);
 put(160,25);put(164,152);memcpy(buf+168,"__HIB",5);
 put(184,0x100000);put(192,128);put(200,512);put(208,64);put(224,1);
 memcpy(buf+232,"__text",6);memcpy(buf+248,"__HIB",5);
 put(264,0x100000);put(272,64);put(280,512);
 put(312,5);put(316,184);put(320,4);put(324,42);put(456,0x100003);
 Layout layout;
 assert(kernel_layout(&file,sizeof(buf),128,&layout));
 assert(layout.entry_file==515&&layout.zero_bytes==64&&layout.ranges==1);
 put(456,0x100040);assert(!fileset(&file));put(456,0x100003);
 put(192,0xfffffff0);put(196,0xffffffff);assert(!fileset(&file));put(196,0);put(192,128);
 put(224,0xffffffff);assert(!fileset(&file));put(224,1);
 assert(fileset(&file));
 assert(preflight(&s,&image)[0]=='I'&&closes==2);
 missing=1;assert(preflight(&s,&image)[0]=='B'&&closes==3);
 short_read=1;assert(!fileset(&file));short_read=0;
 D fields[]={0,4,12,16,20,32,36,48,56,128,132,140,144,148,160,164,168,184,192,200,208,224,232,248,264,272,280,312,316,320,324,456};
 for(unsigned i=0;i<sizeof(fields)/sizeof(*fields);i++){
  D old;memcpy(&old,buf+fields[i],4);put(fields[i],0);assert(!fileset(&file));put(fields[i],old);
 }
 put(52,0xffffffff);assert(!fileset(&file));
}

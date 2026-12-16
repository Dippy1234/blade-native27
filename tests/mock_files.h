#ifdef BLADE_SIZE
static B buf[BLADE_SIZE];
#define EXPECTED_PATH L"\\EFI\\BLADE27\\FLAT.BIN"
#else
static B buf[1024];
#define EXPECTED_PATH L"\\EFI\\BLADE27\\BootKC.kc"
#endif
static U length=sizeof(buf);
static U pos;
static int closes,missing,short_read;
static U seek(File*f,U n){(void)f;pos=n==~(U)0?length:n;return pos>sizeof(buf);}
static U tell(File*f,U*n){(void)f;*n=pos;return 0;}
static U readbuf(File*f,U*n,void*p){
 (void)f;assert(*n<=sizeof(buf)-pos);if(short_read)*n-=1;
 memcpy(p,buf+pos,*n);pos+=*n;return 0;
}
static U closefile(File*f){assert(f);closes++;return 0;}
static File file={.close=closefile,.seek=seek,.getpos=tell,.read=readbuf};
static U openfile(File*f,File**out,const W*name,U mode,U attr){
 assert(f&&mode==1&&!attr&&!memcmp(name,EXPECTED_PATH,sizeof(EXPECTED_PATH)));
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

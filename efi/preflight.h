// EFI preflight only. No path search, writes, allocation of executable pages or transfer.
typedef struct File File;
struct File {
 U rev;
 U (*open)(File*,File**,const W*,U,U);
 U (*close)(File*);
 void *del;
 U (*read)(File*,U*,void*);
 void *write;
 U (*getpos)(File*,U*);
 U (*seek)(File*,U);
};
typedef struct Filesystem {U rev; U (*root)(struct Filesystem*,File**);} Filesystem;
typedef struct {D rev; void *parent,*system,*device;} Loaded;
_Static_assert(__builtin_offsetof(Loaded,device)==24,"LoadedImage.DeviceHandle");
static int read_at(File *f,U off,void *p,U size){
 U n=size;
 return !f->seek(f,off)&&!f->read(f,&n,p)&&n==size;
}
static int fileset(File *f){
 U size=0;
 D h[8];
 if(f->seek(f,~(U)0)||f->getpos(f,&size)||size<64||size>(1ULL<<31))return 0;
 if(!read_at(f,0,h,32)||h[0]!=0xfeedfacf||h[1]!=0x01000007||h[3]!=12)return 0;
 U pos=32,end=32ULL+h[5];
 if(end>size||h[5]>(16U<<20)||!h[4]||h[4]>4096)return 0;
 int kernel=0;
 for(D i=0;i<h[4];i++){
   D cmd[8];
   if(end-pos<8||!read_at(f,pos,cmd,8))return 0;
   D len=cmd[1];
   if(len<8||(len&7)||len>end-pos)return 0;
   if(cmd[0]==0x80000035){
     if(len<40||!read_at(f,pos,cmd,32))return 0;
     U off=(U)cmd[4]|((U)cmd[5]<<32);
     D name=cmd[6];
     if(off<end||off>size-32||name<32||name>=len)return 0;
     static const char target[]="com.apple.kernel";
     char id[sizeof(target)];
     if(len-name>=sizeof(id)){
       if(!read_at(f,pos+name,id,sizeof(id)))return 0;
       D j=0;
       while(j<sizeof(id)&&id[j]==target[j])j++;
       if(j==sizeof(id)){
         D k[8];
         if(kernel||!read_at(f,off,k,32)||k[0]!=0xfeedfacf||k[1]!=0x01000007||
            k[3]!=2||!k[4]||k[4]>4096||k[5]<8*k[4]||k[5]>size-off-32)return 0;
         kernel=1;
       }
     }
   }
   pos+=len;
 }
 return pos==end&&kernel;
}
static const W *preflight(Services *s,void *image){
 Guid loaded={0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0,0xa0,0xc9,0x69,0x72,0x3b}};
 Guid fs={0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 Loaded *li=0; Filesystem *vol=0; File *root=0,*file=0;
 if(handle(image,&loaded,(void**)&li)||!li||!li->device||
    handle(li->device,&fs,(void**)&vol)||!vol||vol->root(vol,&root)||!root)
    return L"Boot filesystem unavailable";
 const W *message=L"BootKC missing or unreadable";
 if(!root->open(root,&file,L"\\EFI\\BLADE27\\BootKC.kc",1,0)&&file){
   message=fileset(file)?L"Intel fileset headers found; trust unchecked":L"Rejected collection headers";
   file->close(file);
 }
 root->close(root);
 return message;
}

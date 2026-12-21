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
#ifdef BLADE_SIZE
#include "collection.h"
#else
#include "kernel_layout.h"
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
         Layout layout;
         if(kernel||!kernel_layout(f,size,off,&layout)||layout.header_va!=pair64(cmd+2))return 0;
         kernel=1;
       }
     }
   }
   pos+=len;
 }
 return pos==end&&kernel;
}
#endif
#ifdef BLADE_SYSTEM
#include "system_probe.h"
#endif
#ifdef BLADE_COLLECTION_ENTRY
#include "collection_entry.h"
#endif
// The kernel file beside this loader: FLAT.BIN for macOS, RECOVERY.BIN for the Recovery loader (both started by the picker).
#ifndef BLADE_FLAT_PATH
#define BLADE_FLAT_PATH L"\\EFI\\BLADE27\\FLAT.BIN"
#endif
static const W *preflight(Services *s,void *image){
 Guid loaded={0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0,0xa0,0xc9,0x69,0x72,0x3b}};
 Guid fs={0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}};
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 Loaded *li=0; Filesystem *vol=0; File *root=0,*file=0;
 if(handle(image,&loaded,(void**)&li)||!li||!li->device||
    handle(li->device,&fs,(void**)&vol)||!vol||vol->root(vol,&root)||!root)
    return L"Boot filesystem unavailable";
#ifdef BLADE_SIZE
 const W *message=L"Research collection missing";
 if(!root->open(root,&file,BLADE_FLAT_PATH,1,0)&&file){
#ifdef BLADE_SYSTEM
   if(!system_sibling(s,li->device))message=L"USB APFS sibling rejected";
   else
#endif
   message=stage_collection(s,file,0x100000);
#else
 const W *message=L"BootKC missing or unreadable";
 if(!root->open(root,&file,L"\\EFI\\BLADE27\\BootKC.kc",1,0)&&file){
   message=fileset(file)?L"Intel fileset headers found; trust unchecked":L"Rejected collection headers";
#endif
#if defined(BLADE_COLLECTION_ENTRY)&&defined(BLADE_WRITABLE_ROOT)
   read_account(root);
#endif
   if(file->close(file)){
#ifdef BLADE_COLLECTION_ENTRY
     discard_pending(s);
     message=L"Collection file close failed";
#endif
   }
 }
 if(root->close(root)){
#ifdef BLADE_COLLECTION_ENTRY
   discard_pending(s);
   message=L"Boot filesystem close failed";
#endif
 }
 return message;
}

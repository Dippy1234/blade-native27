"""The two exceptions for Safari's graphics program (rootprobe/darwin27/safari_gpu.inc): only that program, only root's files in our driver's folder, never writable."""
import subprocess,tempfile,unittest
from pathlib import Path
R=Path(__file__).resolve().parent.parent
CC=str(Path.home()/'xnu86-kit/gpu-build/bin/mac-clang')
FAKE=r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PROT_WRITE 2
#define PROT_EXEC 4
#define S_IWGRP 020
#define S_IWOTH 02
#define DTYPE_VNODE 1
#define MAXPATHLEN 1024
#define ZV_NAMEI 0
typedef struct proc{const char*id;int platform;}*proc_t;
struct vnode{const char*path;unsigned uid,mode;int regular,refs;};
struct fileglob{int type;struct vnode*v;};
struct vnode_attr{unsigned va_uid,va_mode;};
#define VATTR_INIT(a) memset(a,0,sizeof(*(a)))
#define VATTR_WANTED(a,b) (void)0
#define VATTR_IS_SUPPORTED(a,b) 1
#define FILEGLOB_DTYPE(f) ((f)->type)
#define fg_get_data(f) ((f)->v)
static struct proc me;static int held;
static proc_t current_proc(void){return &me;}
static int csproc_get_platform_binary(proc_t p){return p->platform;}
const char*cs_identity_get(proc_t p){return p->id;}
static int vnode_getwithref(struct vnode*v){v->refs++;return 0;}
static void vnode_put(struct vnode*v){v->refs--;}
static int vnode_isreg(struct vnode*v){return v->regular;}
static int vn_getpath(struct vnode*v,char*b,int*n){if(strlen(v->path)>=(size_t)*n)return 28;strcpy(b,v->path);return 0;}
static int vnode_getattr(struct vnode*v,struct vnode_attr*a,void*c){a->va_uid=v->uid;a->va_mode=v->mode;return 0;}
#define vfs_context_current() 0
static void*zalloc(int z){held++;return malloc(MAXPATHLEN);}
static void zfree_(void*p){held--;free(p);}
#define zfree(z,p) zfree_(p)
void blade_say(const char*f,...){}
bool blade_is_gpu_service(void*o){return o==(void*)&me;}
'''
MAIN=r'''
#define D "/Library/GPUBundles/BladeMetal.bundle/Contents/"
int main(void){
 struct{const char*id;int platform;const char*path;unsigned uid,mode;int regular,type,prot,before,after;}t[]={
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0755,1,1,5,1,0},
 {"com.apple.WebKit.GPU",1,"/System/Volumes/Data"D"Frameworks/libvulkan_intel.dylib",0,0644,1,1,5,1,0},
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0755,1,1,5,0,0},
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0755,1,1,7,1,1},      /* writable and runnable */
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0755,1,1,1,1,1},      /* a plain read refused stays refused */
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",501,0755,1,1,5,1,1},    /* not root's */
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0775,1,1,5,1,1},
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0757,1,1,5,1,1},
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0755,0,1,5,1,1},
 {"com.apple.WebKit.GPU",1,D"MacOS/BladeMetal",0,0755,1,2,5,1,1},
 {"com.apple.WebKit.GPU",1,"/Library/GPUBundles/Other.bundle/Contents/MacOS/x",0,0755,1,1,5,1,1},
 {"com.apple.WebKit.GPU",1,"/private/tmp"D"MacOS/BladeMetal",0,0755,1,1,5,1,1},
 {"com.apple.WebKit.GPU",0,D"MacOS/BladeMetal",0,0755,1,1,5,1,1},      /* says so, but is not Apple's */
 {"com.apple.WebKit.GPU.x",1,D"MacOS/BladeMetal",0,0755,1,1,5,1,1},
 {"com.apple.WebKit.WebContent",1,D"MacOS/BladeMetal",0,0755,1,1,5,1,1},
 {0,1,D"MacOS/BladeMetal",0,0755,1,1,5,1,1}};
 for(unsigned i=0;i<sizeof(t)/sizeof(*t);i++){me=(struct proc){t[i].id,t[i].platform};struct vnode v={t[i].path,t[i].uid,t[i].mode,t[i].regular,0};struct fileglob f={t[i].type,&v};
  int e=blade_driver_map(&f,t[i].prot,t[i].before);if(e!=t[i].after||v.refs||held){printf("case %u: %d, refs %d, held %d\n",i,e,v.refs,held);return 1;}}
 me=(struct proc){"com.apple.WebKit.GPU",1};if(blade_driver_open(&me,1)!=0||blade_driver_open(&held,1)!=1||blade_driver_open(&me,0)!=0)return 2;
 me.id="com.apple.WebKit.WebContent";if(blade_driver_open(&me,1)!=1)return 3;
 puts("passed");return 0;}
'''
class SafariGpu(unittest.TestCase):
    def test_rules(self):
        inc=''.join(l for l in (R/'rootprobe/darwin27/safari_gpu.inc').read_text().splitlines(True) if not l.startswith(('#include','extern ')))
        with tempfile.TemporaryDirectory() as t:
            t=Path(t);(t/'s.c').write_text(FAKE+inc+MAIN);r=subprocess.run([CC,'-w','-g','-fsanitize=undefined','-fsanitize-trap=undefined','-o',t/'s',t/'s.c'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr[-1500:])
            r=subprocess.run([t/'s'],capture_output=True,text=True);self.assertEqual((r.returncode,r.stdout),(0,'passed\n'))
    def test_edits_are_there(self):
        t=(R/'tools/root_mount.py').read_text();self.assertEqual(t.count('error = blade_driver_map(fg, prot, error);'),1);self.assertEqual(t.count('error = blade_driver_open(service, error);'),1)
if __name__=='__main__':unittest.main()

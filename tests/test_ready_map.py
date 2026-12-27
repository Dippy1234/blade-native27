"""A system service must never ask amfid about prepared code: amfid would wait for itself (27 Dec 2026, every second start stood still)."""
import re,subprocess,tempfile,unittest
from pathlib import Path
class ReadyMap(unittest.TestCase):
    src=Path('rootprobe/darwin27/ready_map.inc').read_text()
    def test_asked_first(self):
        t=Path('tools/root_mount.py').read_text();i=t.index("'remaining/security__mac_file.c.o'");t=t[i:t.index('],',i)]
        self.assertLess(t.index('blade_ready_refused'),t.rindex('MAC_CHECK(file_check_mmap'));self.assertIn('return EACCES',t)
    def test_translator_stops_at_eacces(self):
        t=Path('hao/generated_code.py').read_text();self.assertIn('if (errno != EPERM || sig >= end) return false;',t)
    def test_logic(self):
        body=self.src[self.src.index('#define BLADE_READY'):]
        c='''#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#define PROT_EXEC 4
#define DTYPE_VNODE 1
#define MAXPATHLEN 1024
#define ZV_NAMEI 0
struct ucred{int uid;};struct fileglob{int type;const char*path;};struct vnode{const char*path;};
static int refs,mem;static struct vnode V;static char B[1024];
#define FILEGLOB_DTYPE(f) ((f)->type)
static int kauth_cred_getuid(struct ucred*c){return c->uid;}
static void*fg_get_data(struct fileglob*f){V.path=f->path;return &V;}
static int vnode_getwithref(struct vnode*v){refs++;return 0;}
static void vnode_put(struct vnode*v){refs--;}
static int vnode_isreg(struct vnode*v){return 1;}
static int vn_getpath(struct vnode*v,char*p,int*n){strcpy(p,v->path);return 0;}
static char*zalloc(int z){mem++;return B;}
#define zfree(z,p) (mem--)
static void*current_proc(void){return 0;}
char*proc_name_address(void*p){return "amfid";}
static void blade_say(const char*f,...){}
'''+body+'''
int main(void){struct{int uid,prot,type;const char*p;int want;}T[]={
{0,5,1,"/Library/Apple/usr/lib/hao/aot/a.aot",1},{0,5,1,"/System/Volumes/Data/Library/Apple/usr/lib/hao/aot/a.aot",1},{88,5,1,"/Library/Apple/usr/lib/hao/aot/a.aot",1},
{501,5,1,"/Library/Apple/usr/lib/hao/aot/a.aot",0},{0,1,1,"/Library/Apple/usr/lib/hao/aot/a.aot",0},{0,5,2,"/Library/Apple/usr/lib/hao/aot/a.aot",0},
{0,5,1,"/Library/Apple/usr/lib/hao/dotnet/a.dll",0},{0,5,1,"/usr/lib/hao/libhao.dylib",0}};
for(unsigned i=0;i<sizeof T/sizeof*T;i++){struct ucred c={T[i].uid};struct fileglob f={T[i].type,T[i].p};if(blade_ready_refused(&c,&f,T[i].prot)!=T[i].want||refs||mem){printf("bad %u\\n",i);return 1;}}return 0;}'''
        with tempfile.TemporaryDirectory() as d:
            Path(d,'t.c').write_text(c)
            sdk=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'
            r=subprocess.run(['mac-clang','-isysroot',str(sdk),'-mmacosx-version-min=26.0','-w','-o',d+'/t',d+'/t.c'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr)
            r=subprocess.run([d+'/t'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout)
if __name__=='__main__':unittest.main()

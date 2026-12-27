"""Only Spotlight's two helpers get the added method, and only with the file in place (rootprobe/darwin27/spotlight_env.inc)."""
import pathlib,subprocess,tempfile,unittest
R=pathlib.Path(__file__).resolve().parents[1]
C=r'''
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#define FREAD 1
#define O_NOFOLLOW 0x100
#define S_IWGRP 020
#define S_IWOTH 02
struct vnode_attr{int va_uid,va_mode;};typedef int vnode_t;typedef void*vfs_context_t;
static int arg=-1,uid,mode,reg=1,there=1,opens,closes;
#define VATTR_INIT(v) ((void)0)
#define VATTR_WANTED(v,f) ((void)0)
static void*vfs_context_kernel(void){return 0;}
static int vnode_open(const char*p,int f,int m,int l,vnode_t*v,void*c){if(!there)return 2;opens++;*v=1;return 0;}
static int vnode_close(vnode_t v,int f,void*c){closes++;return 0;}
static bool vnode_isreg(vnode_t v){return reg;}
static int vnode_getattr(vnode_t v,struct vnode_attr*a,void*c){a->va_uid=uid;a->va_mode=mode;return 0;}
static bool PE_parse_boot_argn(const char*n,void*o,size_t z){if(arg<0)return false;*(int*)o=arg;return true;}
#include "spotlight_env.inc"
#define K "executable_path="
#define F K "/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/Metadata.framework/Versions/A/Support/"
int main(void){
 printf("%d%d%d%d%d%d ",blade_spot_wanted(F"corespotlightd"),blade_spot_wanted(F"managedcorespotlightd"),blade_spot_wanted(F"mds"),blade_spot_wanted(K "/tmp/corespotlightd"),blade_spot_wanted(NULL),blade_spot_wanted(F"xcorespotlightd"));
 printf("%d ",blade_spot_wanted(&(F"corespotlightd")[sizeof(K)-1]));
 arg=0;printf("%d",blade_spot_wanted(F"corespotlightd"));arg=1;printf("%d ",blade_spot_wanted(F"corespotlightd"));
 mode=0755;printf("%d",blade_spot_file(BLADE_SPOT_FILE));mode=0775;printf("%d",blade_spot_file(BLADE_SPOT_FILE));mode=0757;printf("%d",blade_spot_file(BLADE_SPOT_FILE));mode=0755;uid=501;printf("%d",blade_spot_file(BLADE_SPOT_FILE));uid=0;reg=0;printf("%d",blade_spot_file(BLADE_SPOT_FILE));reg=1;there=0;printf("%d ",blade_spot_file(BLADE_SPOT_FILE));
 printf("%d ",opens==closes);arg=-1;
 printf("%d%d%d%d",blade_audio_wanted(K "/usr/libexec/audiomxd"),blade_audio_wanted("/usr/libexec/audiomxd"),blade_audio_wanted(K "/tmp/audiomxd"),blade_audio_wanted(NULL));arg=0;printf("%d ",blade_audio_wanted(K "/usr/libexec/audiomxd"));arg=-1;
#define A "/Applications/Safari.app/Contents/MacOS/Safari"
 printf("%d%d%d%d%d%d%d%d",blade_safari_wanted(K A),blade_safari_wanted(K "/System/Cryptexes/App/System" A),blade_safari_wanted(K "/System/Volumes/Preboot/Cryptexes/App/System" A),blade_safari_wanted(K "/tmp" A),blade_safari_wanted(A),blade_safari_wanted(NULL),blade_safari_wanted(K A "2"),blade_safari_wanted(K "/usr/libexec/audiomxd"));
 arg=0;printf("%d",blade_safari_wanted(K A));}
'''
class T(unittest.TestCase):
    def test_label(self):
        """The kernel's own label in front of the path, where the made source is at hand (24 Dec: the check missed it)."""
        for f in sorted(R.glob('build/surface-mount-*/kern_exec.c'),key=lambda p:p.stat().st_mtime)[-1:]:
            self.assertIn('#define EXECUTABLE_KEY "executable_path="',f.read_text())
    def test(self):
        with tempfile.TemporaryDirectory() as t:
            (pathlib.Path(t)/'a.c').write_text(C)
            subprocess.run(['mac-clang','-w','-I',str(R/'rootprobe/darwin27'),t+'/a.c','-o',t+'/a'],check=True)
            self.assertEqual(subprocess.run([t+'/a'],capture_output=True,text=True).stdout,'110000 0 01 100000 1 10000 111000000')
if __name__=='__main__':unittest.main()

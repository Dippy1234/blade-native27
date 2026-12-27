"""rootprobe/gpu_wait.inc: WindowServer's start waits for every graphics chip but an NVIDIA one that is off."""
import re,subprocess,tempfile,unittest
from pathlib import Path
KEXT=Path.home()/'w/kdk-x86-kexts-25G342/System/Library/Extensions/AppleGraphicsControl.kext/Contents/PlugIns/AppleGPUWrangler.kext/Contents/MacOS/AppleGPUWrangler'
HARNESS=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
typedef uint64_t AbsoluteTime; typedef uint32_t UInt32; struct IORecursiveLock {}; enum { THREAD_AWAKENED = 0 };
struct OSMetaClass { const char *n; const char *getClassName() const { return n; } };
struct OSObject { const OSMetaClass *k; const OSMetaClass *getMetaClass() const { return k; } };
struct OSArray : OSObject { OSObject *o[4]; unsigned n; unsigned getCount() { return n; } OSObject *getObject(unsigned i) { return o[i]; } };
struct OSData : OSObject { uint8_t b[4]; unsigned n; unsigned getLength() { return n; } const void *getBytesNoCopy() { return b; } };
static const OSMetaClass A{"OSArray"}, D{"OSData"}, G{"AppleGPUWrangler_GPU"}, X{"Other"};
template<class T> T *cast(OSObject *o); template<> OSArray *cast(OSObject *o) { return o && o->k == &A ? (OSArray *)o : 0; } template<> OSData *cast(OSObject *o) { return o && o->k == &D ? (OSData *)o : 0; }
#define OSDynamicCast(t, o) cast<t>(o)
static int held; struct IORegistryEntry { OSData *id; OSObject *copyProperty(const char *n) { assert(!strcmp(n, "vendor-id")); held += id != 0; return id; } };
#define OSSafeReleaseNULL(o) do { held -= (o) != 0; (o) = 0; } while (0)
static uint32_t arg, text; static bool PE_parse_boot_argn(const char *n, void *v, int) { if (!strcmp(n, "-v")) return text; assert(!strcmp(n, "blade-gpu-wait")); if (arg) *(uint32_t *)v = arg; return arg; }
static int said, slept; static void blade_say(const char *, ...) { said++; }
static int IORecursiveLockSleepDeadline(IORecursiveLock *, void *, AbsoluteTime d, UInt32 h) { assert(d == 77 && h == 2); slept++; return 1; }
#include "gpu_wait.inc"
struct alignas(8) Chip : OSObject { uint8_t rest[0x100]; uint32_t &flags() { return *(uint32_t *)((uint8_t *)this + 0x24); } void *&at(int o) { return *(void **)((uint8_t *)this + o); } };
int main() {
	OSData nv{{&D}, {0xde, 0x10, 0, 0}, 4}, intel{{&D}, {0x86, 0x80, 0, 0}, 4}, small{{&D}, {0xde}, 1}; IORegistryEntry pn{&nv}, pi{&intel}, ps{&small}, pz{0};
	auto one = [&](uint32_t flags, IORegistryEntry *pci, void *acc, const OSMetaClass *k, uint32_t want, bool sleeps) {
		Chip c{}; c.k = k; c.flags() = flags; c.at(0x70) = pci; c.at(0x88) = acc; OSArray a{{&A}, {&c}, 1}; OSObject *p = &a; IORecursiveLock l; said = slept = 0;
		int r = blade_wrangler_wait(&l, &p, 77, 2); assert(c.flags() == want && slept == sleeps && said == !sleeps && r == (int)sleeps && !held); };
	one(0x20000020, &pn, 0, &G, 0x20000028, false);                         // as found on the Surface
	one(0x20000020, &pi, 0, &G, 0x20000020, true); one(0x20000020, &pn, &nv, &G, 0x20000020, true); one(0x20000022, &pn, 0, &G, 0x20000022, true);
	one(0xa0000020, &pn, 0, &G, 0xa0000020, true); one(0x20000028, &pn, 0, &G, 0x20000028, true);
	one(0x20000020, &pn, 0, &X, 0x20000020, true); one(0x20000020, 0, 0, &G, 0x20000020, true); one(0x20000020, &ps, 0, &G, 0x20000020, true); one(0x20000020, &pz, 0, &G, 0x20000020, true);
	arg = 1; one(0x20000020, &pn, 0, &G, 0x20000020, true); arg = 0; text = 1; one(0x20000020, &pn, 0, &G, 0x20000020, true); text = 0; IORecursiveLock l; OSObject *none = 0; assert(blade_wrangler_wait(&l, &none, 77, 2) == 1 && blade_wrangler_wait(&l, 0, 77, 2) == 1);
	puts("ok");
}
'''
class GPUWait(unittest.TestCase):
    def test_only_a_sleeping_nvidia_chip(self):
        clang=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
        if not clang.exists():self.skipTest('no compiler for macOS programs')
        with tempfile.TemporaryDirectory() as t:
            (Path(t)/'t.cpp').write_text(HARNESS)
            subprocess.run([str(clang),'-x','c++','-std=c++20','-w','-nostdlib++','-fno-exceptions','-fno-rtti','-I','rootprobe','-o',f'{t}/t',f'{t}/t.cpp'],check=True)
            self.assertEqual(subprocess.run([f'{t}/t'],capture_output=True,text=True).stdout,'ok\n')
    def test_places_in_apples_kext(self):
        if not KEXT.exists():self.skipTest('the kext is not here')
        b=KEXT.read_bytes()
        self.assertEqual(b.count(bytes.fromhex('8b4024a90d0000c10f95c12502000008 83f802 0f94c0 08c8'.replace(' ',''))),1)  # flags at 0x24, the marks that end the wait
        r=subprocess.run([Path.home()/'.local/blade-toolchain/bin/llvm-otool','-rv',str(KEXT)],capture_output=True,text=True).stdout
        self.assertEqual(len(re.findall(r'_IORecursiveLockSleepDeadline\b',r)),1)
        for name,at in (('pci',0x70),('acc',0x88)):self.assertGreaterEqual(b.count(b'\x49\x8b\x7f'+bytes([at]) if at<0x80 else b'\x49\x8b\xbf'+at.to_bytes(4,'little')),1,name)
    def test_only_the_wrangler_is_redirected(self):
        t=Path('tools/collection_probe.py').read_text();self.assertIn("im.ident == 'com.apple.AppleGPUWrangler': name = {GPU_WAIT",t);self.assertEqual(t.count("'_blade_wrangler_wait'"),1)
class TreeHold(unittest.TestCase):
    def test_the_hold_is_dropped_exactly_once(self):
        """The kernel adds one to the tree's count; probe.inc or kernelmanagerd's call takes it off, whichever comes first, never both."""
        import root_mount
        pairs=root_mount.DARWIN27_UNITS['kernel-cpp/IOService.o'];source=Path('src/xnu/iokit/Kernel/IOService.cpp').read_text()
        for old,new in pairs:self.assertEqual(source.count(old),1);source=source.replace(old,new)
        body=source.split('IOService::iokitDaemonLaunched(void)')[1].split('\n}\n')[0]
        self.assertEqual(body.count('adjustBusy(-1)'),1);self.assertLess(body.index('OSCompareAndSwap(0, 1, &blade_tree_free)'),body.index('adjustBusy(-1)'))
        self.assertIn('publishUserResource(gIOResourceIOKitKey)',body)
        probe=Path('rootprobe/probe.inc').read_text();at=probe.index('OSCompareAndSwap(0, 1, &blade_tree_free)')
        self.assertIn('uint32_t as_apple = patient;',probe[:at]);self.assertEqual(probe.count('adjustBusy(-1)'),1)
        self.assertEqual(Path('src/xnu/iokit/Kernel/IOStartIOKit.cpp').read_text().count('adjustBusy(1)'),1)
if __name__=='__main__':unittest.main()

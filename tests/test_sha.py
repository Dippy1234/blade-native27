"""rootprobe/sha: SHA-256 by the processor's instructions against Python's, and that the caller's vector registers come back unchanged."""
import hashlib,random,subprocess,tempfile,unittest
from pathlib import Path
H=r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <CommonCrypto/CommonDigest.h>
typedef CC_SHA256_CTX SHA256_CTX;
#define SHA256_Init CC_SHA256_Init
#define SHA256_Update(c, p, n) CC_SHA256_Update(c, p, (CC_LONG)(n))
#define SHA256_Final CC_SHA256_Final
#define CS_HASHTYPE_SHA256 2
#define CS_HASHTYPE_SHA256_TRUNCATED 3
#define Z_WAITOK 0
#define __improbable(x) (x)
#define os_atomic_load(p, o) (*(p))
#define os_atomic_cmpxchg(p, a, b, o) (*(p) == (a) ? (*(p) = (b), 1) : 0)
#define os_atomic_store(p, v, o) (*(p) = (v))
#define CPUID_LEAF7_FEATURE_SHA 1
#define CPUID_FEATURE_SSE4_1 1
static int cpuid_leaf7_features(void) { return 1; } static int cpuid_features(void) { return 1; }
static int off, held; static void disable_preemption(void) { off++; } static void enable_preemption(void) { off--; }
static void *kalloc_data(size_t n, int f) { held++; return malloc(n); } static void kfree_data(void *p, size_t n) { held--; free(p); }
static bool PE_parse_boot_argn(const char *n, void *v, int s) { if (strcmp(n, "blade-sha")) return false; *(uint32_t *)v = 1; return true; }
#include "sha.h"
static uint8_t in[16][16], out[16][16]; static uint32_t st[8]; static uint8_t page[4096];
int main(int c, char **v) {
	static uint8_t b[20000], d[32]; size_t n = fread(b, 1, sizeof(b), stdin);
	for (int t = 2; t < 4; t++) { memset(d, 0, 32); if (blade_sha_page(t, b, n, d)) { for (int i = 0; i < 32; i++) printf("%02x", d[i]); } else printf("no"); puts(""); }
	if (off || held || blade_sha_page(1, b, 4096, d)) return 1;
	for (int i = 0; i < 256; i++) in[i / 16][i % 16] = (uint8_t)(i * 7 + 3);
	__asm__ volatile("movaps (%0),%%xmm0;movaps 16(%0),%%xmm1;movaps 32(%0),%%xmm2;movaps 48(%0),%%xmm3;movaps 64(%0),%%xmm4;movaps 80(%0),%%xmm5;movaps 96(%0),%%xmm6;movaps 112(%0),%%xmm7;"
	 "movaps 128(%0),%%xmm8;movaps 144(%0),%%xmm9;movaps 160(%0),%%xmm10;movaps 176(%0),%%xmm11;movaps 192(%0),%%xmm12;movaps 208(%0),%%xmm13;movaps 224(%0),%%xmm14;movaps 240(%0),%%xmm15;"
	 "movq %1,%%r12;movq %2,%%rdi;movq %3,%%rsi;movq $64,%%rdx;callq _blade_sha_kernel;"
	 "movaps %%xmm0,(%%r12);movaps %%xmm1,16(%%r12);movaps %%xmm2,32(%%r12);movaps %%xmm3,48(%%r12);movaps %%xmm4,64(%%r12);movaps %%xmm5,80(%%r12);movaps %%xmm6,96(%%r12);movaps %%xmm7,112(%%r12);"
	 "movaps %%xmm8,128(%%r12);movaps %%xmm9,144(%%r12);movaps %%xmm10,160(%%r12);movaps %%xmm11,176(%%r12);movaps %%xmm12,192(%%r12);movaps %%xmm13,208(%%r12);movaps %%xmm14,224(%%r12);movaps %%xmm15,240(%%r12);"
	 : : "r"(in), "b"(out), "r"(st), "r"(page) : "memory", "cc", "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "xmm0","xmm1","xmm2","xmm3","xmm4","xmm5","xmm6","xmm7","xmm8","xmm9","xmm10","xmm11","xmm12","xmm13","xmm14","xmm15");
	puts(memcmp(in, out, 256) ? "registers changed" : "registers kept"); return 0;
}
'''
class Sha(unittest.TestCase):
    def test_against_python(self):
        clang=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
        if not clang.exists():self.skipTest('no compiler for macOS programs')
        with tempfile.TemporaryDirectory() as t:
            (Path(t)/'t.c').write_text(H.replace('in[16][16], out[16][16]','in[16][16] __attribute__((aligned(16))), out[16][16] __attribute__((aligned(16)))'))
            subprocess.run([str(clang),'-O2','-w','-msha','-msse4.1','-DBLADE_SHA_TEST','-I','rootprobe/sha','-o',f'{t}/t',f'{t}/t.c','rootprobe/sha/sha_ni.c','rootprobe/sha/sha_save.S'],check=True)
            r=random.Random(5)
            for n in (64,128,640,4032,4096,4160,8192,16320,16384):
                data=r.randbytes(n);out=subprocess.run([f'{t}/t'],input=data,capture_output=True).stdout.decode().split('\n')
                self.assertEqual(out.pop(0),"blade-sha: page checks by the processor's SHA instructions: on")
                self.assertEqual(out[:3],[hashlib.sha256(data).hexdigest()]*2+['registers kept'])
            for n in (0,1,63,65,4095,16448):
                self.assertEqual(subprocess.run([f'{t}/t'],input=r.randbytes(n),capture_output=True).stdout.decode().split('\n')[0],'no')
    def test_no_interrupts(self):
        s=Path('rootprobe/sha/sha_save.S').read_text();at=[s.index(x) for x in ('pushfq','\tcli\n','\tclts\n','callq _blade_sha_blocks','movq %rbx, %cr0','popfq')]
        self.assertEqual(at,sorted(at))                  # off before the registers are switched on, back only when all is as it was
        h=Path('rootprobe/sha/sha.h').read_text();self.assertIn('wanted = 0;',h);self.assertIn('PE_parse_boot_argn("-v"',h)
if __name__=='__main__':unittest.main()

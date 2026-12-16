// Run the pinned tsc_init with the Blade CPUID profile and the real EFI tree.
// Unsupported CPU paths abort before any access to privileged registers.
typedef int boolean_t;
#define FALSE 0
typedef struct { uint32_t numerator,denominator; } cpuid_tsc_leaf_t;
typedef struct { cpuid_tsc_leaf_t cpuid_tsc_leaf; unsigned cpuid_model; } i386_cpu_info_t;
static i386_cpu_info_t blade_info={{120,2}};
enum {CPUFAMILY_INTEL_KABYLAKE,CPUFAMILY_INTEL_ICELAKE,CPUFAMILY_INTEL_COMETLAKE,
      CPUFAMILY_INTEL_SKYLAKE,CPUFAMILY_INTEL_PENRYN};
#define cpuid_cpufamily() CPUFAMILY_INTEL_ICELAKE
#define cpuid_info() (&blade_info)
#define cpuid_vmm_present() 0
#define cpuid_vmm_info() (&vmm)
static struct {unsigned cpuid_vmm_tsc_frequency,cpuid_vmm_bus_frequency;} vmm;
#define cpuid_family() (abort(),0)
#define CPUID_MODEL_SKYLAKE_W 1
#define is_xeon_sp(x) 0
#define rdmsr64(x) (abort(),0ULL)
#define tmrCvt(a,b) (abort(),0ULL)
#define BASE_ART_CLOCK_SOURCE_SP (abort(),0ULL)
#define BASE_ART_CLOCK_SOURCE (abort(),0ULL)
#define BASE_NHM_CLOCK_SOURCE (abort(),0ULL)
#define kprintf(...) ((void)0)
#include "tsc_reader.h"
static void check_clock(void){
    DTEntry platform;
    const void *data;
    unsigned n;
    assert(SecureDTLookupEntry(NULL,"/efi/platform",&platform)==kSuccess);
    assert(SecureDTGetProperty(platform,"ARTFrequency",&data,&n)==kSuccess && n==8 && !((uintptr_t)data&7));
    assert(SecureDTGetProperty(platform,"blade-cpuid-ratio",&data,&n)==kSuccess && n==8);
    uint32_t ratio[2];
    memcpy(ratio,data,8);
    assert(ratio[0]==2 && ratio[1]==120);
    assert(SecureDTGetProperty(platform,"InitialTSC",&data,&n)==kSuccess && n==8 && !((uintptr_t)data&7));
    tsc_init();
    assert(tsc_at_boot && tsc_at_boot==*(const uint64_t*)data);
    assert(tscFreq==2304000000ULL && busFreq==tscFreq && tscGranularity==1);
    assert(tscFCvtt2n==((1000000000ULL<<32)/tscFreq));
    assert(tscFCvtn2t==UINT64_MAX/tscFCvtt2n);
}

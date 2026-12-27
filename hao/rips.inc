/* Measuring build only (HAO_PERF_BUILD): HAO_RIPS=folder notes 2000 times a second where the main thread is, for HAO_RIPS_FROM to HAO_RIPS_TO ms after the start, then writes <pid>.rips:
 * HAO_RIPS_STACK=1 writes <pid>.stacks too: for each sample the offsets in libhao of the frames above it.
 * lines "address count file offset", and for memory without a file the bytes of the page. */
#include <dlfcn.h>
#include <libproc.h>
#include <mach/mach.h>
#include <pthread.h>
#include <sys/proc_info.h>
static pthread_t rips_main;
static int rips_cmp(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }
static void *rips_thread(void *arg)
{
    (void)arg;
    const char *dir = getenv("HAO_RIPS"), *f = getenv("HAO_RIPS_FROM"), *u = getenv("HAO_RIPS_TO");
    const int from = f ? atoi(f) : 0, n = ((u ? atoi(u) : 6000) - from) * 2;
    uint64_t *r = malloc((size_t)n * 8);
    int got = 0;
    FILE *st = NULL;
    Dl_info me;
    dladdr((void *)(uintptr_t)rips_cmp, &me);
    const uint64_t lib = (uint64_t)(uintptr_t)me.dli_fbase;
    if (getenv("HAO_RIPS_STACK")) { char sn[1024]; snprintf(sn, sizeof sn, "%s/%d.stacks", dir, getpid()); st = fopen(sn, "w"); }
    mach_port_t th = pthread_mach_thread_np(rips_main);
    usleep((unsigned)from * 1000);
    for (int k = 0; k < n; k++) {
        x86_thread_state64_t s;
        thread_basic_info_data_t b;
        mach_msg_type_number_t c = x86_THREAD_STATE64_COUNT, d = THREAD_BASIC_INFO_COUNT;
        if (thread_info(th, THREAD_BASIC_INFO, (thread_info_t)&b, &d) == 0 && b.run_state == TH_STATE_RUNNING &&
            thread_get_state(th, x86_THREAD_STATE64, (thread_state_t)&s, &c) == 0) {
            r[got++] = s.__rip;
            if (st) {
                uint64_t fp = s.__rbp, w[2];
                if (s.__rip - lib < 0x480000) fprintf(st, "%llx ", (unsigned long long)(s.__rip - lib)); else fputs("- ", st);
                for (int q = 0; q < 48 && fp; q++) {
                    mach_vm_size_t m = 0;
                    if (mach_vm_read_overwrite(mach_task_self(), fp, 16, (mach_vm_address_t)(uintptr_t)w, &m) != 0 || w[0] <= fp) break;
                    if (w[1] - lib < 0x480000) fprintf(st, "%llx ", (unsigned long long)(w[1] - lib));
                    fp = w[0];
                }
                fputc('\n', st);
            }
        }
        usleep(440);
    }
    if (st) fclose(st);
    char name[1024];
    snprintf(name, sizeof name, "%s/%d.rips", dir, getpid());
    FILE *o = fopen(name, "w");
    if (!o) return NULL;
    qsort(r, (size_t)got, 8, rips_cmp);
    uint64_t page = 0;
    for (int k = 0; k < got;) {
        int j = k;
        while (j < got && r[j] == r[k]) j++;
        struct proc_regionwithpathinfo p;
        memset(&p, 0, sizeof p);
        proc_pidinfo(getpid(), PROC_PIDREGIONPATHINFO, r[k], &p, sizeof p);
        const char *path = p.prp_vip.vip_path;
        fprintf(o, "%llx %d %s %llx\n", (unsigned long long)r[k], j - k, path[0] ? path : "-", (unsigned long long)(r[k] - p.prp_prinfo.pri_address + p.prp_prinfo.pri_offset));
        if (!path[0] && page != (r[k] & ~4095ull)) {
            page = r[k] & ~4095ull;
            uint8_t b[4096];
            mach_vm_size_t m = 0;
            if (mach_vm_read_overwrite(mach_task_self(), page, 4096, (mach_vm_address_t)(uintptr_t)b, &m) == 0) {
                fprintf(o, "page %llx ", (unsigned long long)page);
                for (int q = 0; q < 4096; q++) fprintf(o, "%02x", b[q]);
                fputc('\n', o);
            }
        }
        k = j;
    }
    fclose(o);
    return NULL;
}
__attribute__((constructor)) static void rips_start(void)
{
    pthread_t t;
    if (!getenv("HAO_RIPS")) return;
    rips_main = pthread_self();
    pthread_create(&t, NULL, rips_thread, NULL);
    pthread_detach(t);
}

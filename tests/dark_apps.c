// rootprobe/darwin27/dark_apps.inc with pretend programs.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define MAXCOMLEN 16
#define LCK_MTX_DECLARE_ATTR(n, a, b) int n
#define TASK_NULL ((task_t)0)
#define PROC_NULL ((proc_t)0)
enum { KERN_SUCCESS, KERN_FAILURE = 5, PROC_RETURNED = 0, PROC_ALLPROCLIST = 1, PWAIT = 32, PCATCH = 256, hz = 100 };
typedef struct task { int paused, refs; } *task_t;
typedef struct proc { const char *name; int pid; uint64_t unique; struct task t; int refs; bool gone; } *proc_t;
static struct proc all[12] = { { "launchd", 1, 1 }, { "WallpaperAerials", 547, 90 }, { "WallpaperAgent", 513, 80 }, { "VTDecoderXPCServ", 600, 95 }, { "legacyScreenSave", 700, 99 }, { "xpcproxy", 800, 101 }, { "WallpaperAerials", 547, 200, .gone = true } };
static proc_t me = &all[5]; static int locked, slept, wrong; static uint64_t tid = 7; static long up = 1000; static unsigned dark = 1;
struct timeval { long tv_sec; int tv_usec; };
static void microuptime(struct timeval *t) { t->tv_sec = up; }
static int tsleep(void *c, int p, const char *m, int t) { slept = t; return !(p & PCATCH) || !c || !m; }
static void lck_mtx_lock(int *l) { locked += ++*l; } static void lck_mtx_unlock(int *l) { --*l; }
static task_t proc_task(proc_t p) { return &p->t; } static int proc_pid(proc_t p) { return p->pid; } static uint64_t proc_uniqueid(proc_t p) { return p->unique; }
static void task_reference(task_t t) { t->refs++; } static void task_deallocate(task_t t) { t->refs--; }
static int task_pidsuspend(task_t t) { return t->paused ? KERN_FAILURE : (t->paused = 1, KERN_SUCCESS); } static int task_pidresume(task_t t) { return t->paused ? (t->paused = 0, KERN_SUCCESS) : KERN_FAILURE; }
static proc_t proc_find(int pid) { for (int i = 0; i < 12; i++) if (all[i].name && !all[i].gone && all[i].pid == pid) { all[i].refs++; return &all[i]; } return PROC_NULL; }
static void proc_rele(proc_t p) { p->refs--; }
static void proc_iterate(unsigned f, int (*c)(proc_t, void *), void *a, void *x, void *y) { (void)f; (void)x; (void)y; for (int i = 0; i < 12; i++) if (all[i].name && !all[i].gone) c(&all[i], a); }
static proc_t current_proc(void) { return me; } static int current_thread(void) { return 0; } static uint64_t thread_tid(int t) { (void)t; return tid; }
unsigned int blade_screen_is_dark(void) { return dark; }
char *proc_name_address(void *p) { return (char *)(uintptr_t)((proc_t)p)->name; }
#include "../rootprobe/darwin27/dark_apps.inc"
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); wrong = 1; } } while (0)
int main(void) {
	blade_apps_dark(); blade_apps_dark();
	CHECK(all[1].t.paused && all[4].t.paused && !all[0].t.paused && !all[2].t.paused && !all[3].t.paused && !all[5].t.paused && blade_paused_count == 2);
	blade_apps_lit(); CHECK(!all[1].t.paused && !all[4].t.paused && !blade_paused_count); blade_apps_lit();
	all[4].t.paused = 1; blade_apps_dark(); blade_apps_lit(); CHECK(all[4].t.paused && !all[1].t.paused); all[4].t.paused = 0;                 // paused by somebody else: left so
	blade_apps_dark(); all[1].gone = true; all[6].gone = false; all[6].t.paused = 1; blade_apps_lit(); CHECK(all[6].t.paused); all[6].t.paused = 0;   // its number belongs to a new program
	blade_apps_dark(); CHECK(all[6].t.paused); blade_apps_lit(); CHECK(!all[6].t.paused);
	dark = 0; blade_apps_dark(); CHECK(!blade_paused_count && !all[6].t.paused); dark = 1;                                                       // lit just now
	for (int i = 0; i < 12; i++) all[i] = (struct proc){ "WallpaperAerials", 900 + i, 300 + (uint64_t)i }; blade_apps_dark(); CHECK(blade_paused_count == BLADE_PAUSED); blade_apps_lit();
	for (int i = 0; i < 12; i++) CHECK(!all[i].t.paused && !all[i].t.refs && !all[i].refs);
	struct proc x = { "xpcproxy", 1, 1 }, sh = { "zsh", 2, 2 }; me = &x;
	blade_refuse_rest(true); CHECK(!slept); blade_refuse(); tid = 8; blade_refuse_rest(true); CHECK(!slept); tid = 7; blade_refuse_rest(true); CHECK(slept == 6000); slept = 0; blade_refuse_rest(true); CHECK(!slept);
	up = 100; blade_refuse(); blade_refuse_rest(true); CHECK(!slept && !blade_refused[0]); up = 1000; me = &sh; blade_refuse(); CHECK(!blade_refused[0]); me = &x; blade_refuse(); blade_refuse_rest(false); CHECK(!slept && !blade_refused[0]);
	puts(wrong ? "WRONG" : "right"); return wrong;
}

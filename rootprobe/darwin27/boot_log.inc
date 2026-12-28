/*
 * The laptop has no debug port, and the login screen covers the console. What blade_say() collects (threads.c) goes to
 * a file on the Data volume every two seconds, from the moment that volume is there. tools/read_log.py reads it on Arch.
 */
#include <sys/vnode_internal.h>
#include <sys/fcntl.h>
#include <i386/proc_reg.h>
extern int rdmsr64_carefully(uint32_t msr, uint64_t *val);
extern int wrmsr_carefully(uint32_t msr, uint64_t val);
extern void mp_rendezvous_no_intrs(void (*action_func)(void *), void *arg);
extern size_t blade_log_take(char *, size_t);
extern uuid_string_t fake_bootuuid;

#ifndef BLADE_VM_DISK
static uint64_t blade_cpu_base_mhz = 2304;

struct blade_hwp_cfg {
	uint64_t req;
	bool has_hwp;
	bool clear_turbo_dis;
};

static void
blade_hwp_enable_cpu(void *arg)
{
	const struct blade_hwp_cfg *cfg = (const struct blade_hwp_cfg *)arg;
	uint64_t v = 0;

	if (cfg->clear_turbo_dis && rdmsr64_carefully(0x1a0, &v) == 0 && (v & (1ULL << 38))) {
		(void)wrmsr_carefully(0x1a0, v & ~(1ULL << 38));
	}
	if (cfg->has_hwp && rdmsr64_carefully(0x770, &v) == 0 && !(v & 1)) {
		(void)wrmsr_carefully(0x770, 1);
	}
}

/* The start is the heaviest work of the day: the chip's highest speed until 25 s, then the everyday request. blade-hwp-boot=0: never. */
static uint64_t blade_hwp_everyday;

static void
blade_hwp_req_cpu(void *arg)
{
	const uint64_t req = *(const uint64_t *)arg;
	if (req) {
		(void)wrmsr_carefully(0x774, req);
	}
}

/* Enable Intel SpeedShift (HWP) + balanced Turbo Boost on all CPUs in two steps:
 * 1) Enable IA32_PM_ENABLE (0x770) so IA32_HWP_CAPABILITIES (0x771) becomes readable;
 * 2) Program IA32_HWP_REQUEST (0x774) with min=lowest (400 MHz cool idle), max=3.8 GHz (thermal-safe), balanced EPP=0x80.
 * boot-args: blade-hwp=0 skips this; blade-hwp-max=N sets max ratio (default 38 = 3.8 GHz); blade-hwp-epp=N sets EPP. */
static void
blade_hwp_init(void)
{
	static uint32_t once;
	if (__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
		return;
	}
	uint32_t wanted = 1, max_cap = 38, epp_arg = 0x80;
	uint64_t plat = 0, misc0 = 0, misc1 = 0, pm0 = 0, pm1 = 0, cap = 0, req0 = 0, req1 = 0, stat = 0;

	if (rdmsr64_carefully(0xce, &plat) == 0 && ((plat >> 8) & 0xff) >= 8) {
		blade_cpu_base_mhz = ((plat >> 8) & 0xff) * 100ULL;
	}
	PE_parse_boot_argn("blade-hwp", &wanted, sizeof(wanted));
	PE_parse_boot_argn("blade-hwp-max", &max_cap, sizeof(max_cap));
	PE_parse_boot_argn("blade-hwp-epp", &epp_arg, sizeof(epp_arg));
	uint32_t eax = 6, ebx = 0, ecx = 0, edx = 0;
	__asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx));
	const bool has_hwp = (eax & (1u << 7)) != 0;
	const bool has_epp = (eax & (1u << 10)) != 0;
	(void)rdmsr64_carefully(0x1a0, &misc0);
	(void)rdmsr64_carefully(0x770, &pm0);
	(void)rdmsr64_carefully(0x774, &req0);
	if (!wanted) {
		(void)rdmsr64_carefully(0x771, &cap);
		blade_say("blade-hwp: off (base %llu MHz, cap %#llx, req %#llx, pm %#llx, misc %#llx)\n",
		    blade_cpu_base_mhz, cap, req0, pm0, misc0);
		return;
	}
	struct blade_hwp_cfg cfg = { 0, has_hwp, (misc0 & (1ULL << 38)) != 0 };
	mp_rendezvous_no_intrs(blade_hwp_enable_cpu, &cfg);
	(void)rdmsr64_carefully(0x770, &pm1);
	(void)rdmsr64_carefully(0x771, &cap);
	if (has_hwp && (pm1 & 1) && cap) {
		uint32_t highest = (uint32_t)(cap & 0xff);
		uint32_t guaranteed = (uint32_t)((cap >> 8) & 0xff);
		uint32_t lowest = (uint32_t)((cap >> 24) & 0xff);
		uint32_t min_p = lowest ? lowest : 4;
		uint32_t max_p = highest < guaranteed ? guaranteed : highest;
		if (max_cap >= guaranteed && max_cap < max_p) {
			max_p = max_cap;
		}
		if (min_p > max_p) {
			min_p = max_p;
		}
		uint32_t epp = has_epp ? (epp_arg & 0xffu) : 0u;
		uint64_t new_req = (uint64_t)min_p | ((uint64_t)max_p << 8) | ((uint64_t)epp << 24);
		uint32_t boost = 1;
		PE_parse_boot_argn("blade-hwp-boot", &boost, sizeof(boost));
		if (boost && highest >= max_p) {
			blade_hwp_everyday = new_req;
			new_req = (uint64_t)min_p | ((uint64_t)highest << 8);
		}
		mp_rendezvous_no_intrs(blade_hwp_req_cpu, &new_req);
	}
	(void)rdmsr64_carefully(0x1a0, &misc1);
	(void)rdmsr64_carefully(0x774, &req1);
	(void)rdmsr64_carefully(0x198, &stat);
	blade_say("blade-hwp: base %llu MHz, cap %#llx, req %#llx->%#llx, pm %#llx->%#llx, misc %#llx->%#llx, ratio %llu\n",
	    blade_cpu_base_mhz, cap, req0, req1, pm0, pm1, misc0, misc1, (stat >> 8) & 0xff);
}
#endif

#ifndef BLADE_VM_DISK
static void
blade_hwp_calm(void)
{
	uint64_t everyday = blade_hwp_everyday;
	if (everyday) {
		blade_hwp_everyday = 0;
		mp_rendezvous_no_intrs(blade_hwp_req_cpu, &everyday);
		blade_say("blade-hwp: the start is over, everyday request %#llx\n", everyday);
	}
}

/* debug.blade_speed (idle_sysctl.c): highest speed in 100 MHz * 1000 + how much to save (0 fastest, 255 thriftiest). 0: speed is not ours to set. */
int blade_speed_now(void);
int blade_speed_set(int value);
int
blade_speed_now(void)
{
	uint64_t on = 0, req = 0;

	if (rdmsr64_carefully(0x770, &on) != 0 || !(on & 1) || rdmsr64_carefully(0x774, &req) != 0) {
		return 0;
	}
	return (int)((req >> 8) & 0xff) * 1000 + (int)((req >> 24) & 0xff);
}

int
blade_speed_set(int value)
{
	uint64_t cap = 0, req = 0;
	const int most = value / 1000, save = value % 1000;

	if (blade_speed_now() == 0 || rdmsr64_carefully(0x771, &cap) != 0 || rdmsr64_carefully(0x774, &req) != 0) {
		return 45;                              /* ENOTSUP */
	}
	if (value < 0 || save > 255 || most < 12 || most > (int)(cap & 0xff)) {
		return 22;                              /* EINVAL: never under 1.2 GHz, never over what the chip offers */
	}
	req = (req & 0xff) | ((uint64_t)most << 8) | ((uint64_t)save << 24);
	blade_hwp_everyday = 0;                         /* asked for by hand: the end of the start does not change it again */
	mp_rendezvous_no_intrs(blade_hwp_req_cpu, &req);
	return 0;
}

/* debug.blade_speed_auto 1 (boot-arg blade-speed-auto=1, never in Diagnose Mode): speed_auto.h decides. Setting debug.blade_speed by hand ends it. */
#include "speed_auto.h"
extern unsigned int blade_busy_processors(void);        /* threads.c */
extern unsigned int blade_pictures_shown;               /* flip.inc */
unsigned int blade_speed_auto;
extern bool blade_charger_in(void);             /* probe.inc */

static void
blade_speed_thread(__unused void *parameter, __unused wait_result_t result)
{
	static int wake;
	static struct blade_speed_auto state;
	uint32_t turn = 0, eax = 6, ebx = 0, ecx = 0, edx = 0;
	bool charger = false, no_burst = false;
	int last = 0;
	unsigned shown = blade_pictures_shown;

	__asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "+c"(ecx), "=d"(edx));
	const bool sensor = (eax & (1u << 6)) != 0;

	for (int i = 0; i < 40; i++) {                  /* the start keeps its own speed */
		(void)tsleep(&wake, PWAIT, "bladespeed", hz);
	}
	for (;; turn++) {
		if (!blade_speed_auto) {
			last = 0;
			bzero(&state, sizeof(state));
			(void)tsleep(&wake, PWAIT, "bladespeed", 2 * hz);
			continue;
		}
		if (turn % 20 == 0) {
			charger = blade_charger_in();
		}
		const unsigned busy = blade_busy_processors();
		uint64_t status = 0, target = 0;
		unsigned degrees = 0;
		if (sensor && rdmsr64_carefully(0x1b1, &status) == 0 && rdmsr64_carefully(0x1a2, &target) == 0) {
			const unsigned limit = (unsigned)(target >> 16) & 0xff, below = (unsigned)(status >> 16) & 0x7f;
			degrees = limit < 80 || limit > 115 || below + 10 > limit ? 0 : limit - below;
		}
		const unsigned pictures = blade_pictures_shown - shown;
		shown += pictures;
		const int wanted = blade_speed_step(&state, busy, degrees, charger, no_burst ? 0 : pictures);
		if (wanted != last && blade_speed_auto) {
			if (blade_speed_set(wanted) != 0) {
				if (wanted == BLADE_SPEED_MOVING) {     /* a chip that does not reach it */
					no_burst = true;
					continue;
				}
				blade_say("blade-speed: the chip refuses %d, the automatic is off\n", wanted);
				blade_speed_auto = 0;
				continue;
			}
			if (wanted != BLADE_SPEED_MOVING && last != BLADE_SPEED_MOVING) {       /* not each drag */
				blade_say("blade-speed: %d (%u busy, %u degrees, charger %d)\n", wanted, busy, degrees, charger);
			}
			last = wanted;
		}
		(void)tsleep(&wake, PWAIT, "bladespeed", hz / 4);
	}
}

static void
blade_speed_start(void)
{
	char word[8];
	thread_t thread;

	(void)PE_parse_boot_argn("blade-speed-auto", &blade_speed_auto, sizeof(blade_speed_auto));
	if (PE_parse_boot_argn("-v", word, sizeof(word))) {
		blade_speed_auto = 0;
	}
	if (kernel_thread_start(blade_speed_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
}

extern unsigned int vm_page_free_count, vm_page_wire_count;
static volatile bool blade_log_stop, blade_log_open;

/* Full speed before launchd (probe.inc), not only at the login: the start is the heaviest work of the day. */
void blade_full_speed(void);
void
blade_full_speed(void)
{
	blade_hwp_init();
}

/* Before the Data volume is unmounted. */
void blade_log_close(void);
void
blade_log_close(void)
{
	static int closing;
	blade_log_stop = true;
	for (int i = 0; i < 50 && blade_log_open; i++) {
		(void)tsleep(&closing, PWAIT, "bladelog", hz / 10);
	}
}

int blade_late;                 /* for the panic screen (surface_marks.c) */

#ifndef BLADE_RECOVERY
/* The log of the start before, kept once: after a crash it holds the last seconds. */
static void
blade_log_keep(vfs_context_t ctx, char *part, size_t room)
{
	vnode_t from = NULLVP, to = NULLVP;
	off_t at = 0, size = 0;

	if (vnode_open("/System/Volumes/Data/private/var/db/blade-boot.log", FREAD | O_NOFOLLOW, 0, 0, &from, ctx)) {
		return;
	}
	if (vnode_size(from, &size, ctx) == 0 && size > 0 && size < (40 << 20) &&
	    vnode_open("/System/Volumes/Data/private/var/db/blade-boot.before.log", O_CREAT | FWRITE | O_NOFOLLOW, 0600, 0, &to, ctx) == 0) {
		int error = vnode_setsize(to, 0, 0, ctx);
		while (!error && at < size) {
			const int most = (int)(size - at < (off_t)room ? size - at : (off_t)room);
			error = vn_rdwr(UIO_READ, from, part, most, at, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), NULL, vfs_context_proc(ctx));
			if (!error) {
				error = vn_rdwr(UIO_WRITE, to, part, most, at, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), NULL, vfs_context_proc(ctx));
			}
			at += most;
		}
		vnode_close(to, FWRITE, ctx);
	}
	vnode_close(from, FREAD, ctx);
}
#endif

static void
blade_log_thread(__unused void *parameter, __unused wait_result_t result)
{
	static char part[16384];
	static int wake;
	vfs_context_t ctx = vfs_context_kernel();
	vnode_t file = NULLVP;
	off_t at = 0;
	size_t size;
	blade_late = 1;
#ifndef BLADE_RECOVERY
	blade_log_keep(ctx, part, sizeof(part));
#endif
#ifdef BLADE_RECOVERY
	/* Apple's Recovery has no Data volume: on its own HFS+ partition of the stick, if it is writable by then. */
	int error = vnode_open("/blade-boot.log", O_CREAT | O_TRUNC | FWRITE | O_NOFOLLOW, 0600,
#else
	int error = vnode_open("/System/Volumes/Data/private/var/db/blade-boot.log", O_CREAT | O_TRUNC | FWRITE | O_NOFOLLOW, 0600,
#endif
	    0, &file, ctx);

	/* O_TRUNC is not honoured here: the end of a longer, older log stayed behind the new one. */
	if (error == 0) {
		error = vnode_setsize(file, 0, 0, ctx);
	}
	while (error == 0 && at < (32 << 20)) {
		static uint64_t beat;
		clock_sec_t up, now;
		clock_usec_t part_of;
		clock_get_system_microtime(&up, &part_of);
		clock_get_calendar_microtime(&now, &part_of);
		if (up >= 25) {
			blade_hwp_calm();
		}
		if (up >= beat) {
			beat = up + 10;
			static int reports;
			if (up >= 60 + 60 * (uint64_t)reports && reports < 3) {
				extern void blade_wireless_report(const char *when);
				reports++;
				blade_wireless_report("later");
			}
			/* This processor's real speed over the last 10 s interval using APERF/MPERF and platform base MHz. */
			static uint64_t prev_real, prev_base;
			const uint64_t real = rdmsr64(0xe8), base = rdmsr64(0xe7);
			const uint64_t dr = real - prev_real, db = base - prev_base;
			prev_real = real;
			prev_base = base;
			const uint64_t mhz = (db >> 16) ? (dr >> 16) * blade_cpu_base_mhz / (db >> 16) : 0;
			blade_say("blade-beat up %llu s, clock %llu, free %u MB, wired %u MB, cpu %llu MHz (ratio %llu)\n", (uint64_t)up,
			    (uint64_t)now, vm_page_free_count / 256, vm_page_wire_count / 256, mhz,
			    rdmsr64(0x198) >> 8 & 0xff);
		}
		bool wrote = false, last = blade_log_stop, hurry = false;
		while (error == 0 && (size = blade_log_take(part, sizeof(part))) != 0) {
			error = vn_rdwr(UIO_WRITE, file, part, (int)size, at, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), NULL,
			    vfs_context_proc(ctx));
			at += size;
			wrote = true;
			hurry = hurry || strnstr(part, "NVRM", size) != NULL;       /* the new driver: on the disk at once */
		}
		if (wrote && error == 0) {
			static clock_sec_t next_sync;
			if (last || hurry || up >= next_sync) {
				next_sync = up + 30;
				(void)VNOP_FSYNC(file, MNT_WAIT, ctx);
				if (last) {
					(void)VNOP_IOCTL(file, F_FULLFSYNC, (caddr_t)NULL, 0, ctx);
				}
			}
		}
		if (last) {
			break;
		}
		for (int i = 0; i < 20 && !blade_log_stop; i++) {
			(void)tsleep(&wake, PWAIT, "bladelog", hz / 10);
		}
	}
	blade_hwp_calm();                               /* also when the log could not be opened or written */
	if (file != NULLVP) {
		vnode_close(file, FWRITE, ctx);
	}
	blade_log_open = false;
	if (error) {
		printf("Blade Native 27: the boot log stopped (%d)\n", error);
	}
	thread_terminate(current_thread());
}
#endif

#ifndef BLADE_VM_DISK
#include "metal_try.inc"
#endif

/* Once, when opendirectoryd starts: the Data volume is mounted and the login programs have not started. */
static void
blade_login_ready(void)
{
	static uint32_t once;
	if (__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
		return;
	}
	/*
	 * kern.bootuuid. boot.efi names the volume group in /chosen boot-uuid; our loader does not, because IOKit would then
	 * choose the root by it. Without it AppSSODaemon dies at each request, and the login screen asks it about accounts.
	 */
	strlcpy(fake_bootuuid, BLADE_VOLUME_GROUP, sizeof(uuid_string_t));
	blade_say("blade-setup kern.bootuuid set\n");
#ifndef BLADE_VM_DISK
	blade_hwp_init();
	thread_t thread;
	blade_log_open = true;
	if (kernel_thread_start(blade_log_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	} else {
		blade_log_open = false;
		blade_hwp_calm();
	}
	blade_speed_start();
	extern void blade_watch_start(void);
	blade_watch_start();
	extern void blade_gpu_test(void);
	blade_gpu_test();
	extern bool blade_gpu_publish(bool metal);
	extern void blade_screen_publish(bool metal);
	blade_screen_publish(blade_gpu_publish(blade_metal_may()));
#endif
}

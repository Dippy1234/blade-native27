/*
 * The laptop has no debug port, and the login screen covers the console. What blade_say() collects (threads.c) goes to
 * a file on the Data volume every two seconds, from the moment that volume is there. tools/read_log.py reads it on Arch.
 */
#include <sys/vnode_internal.h>
#include <sys/fcntl.h>
#include <i386/proc_reg.h>
extern size_t blade_log_take(char *, size_t);
extern uuid_string_t fake_bootuuid;

#ifndef BLADE_VM_DISK
extern unsigned int vm_page_free_count, vm_page_wire_count;
static volatile bool blade_log_stop, blade_log_open;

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

static void
blade_log_thread(__unused void *parameter, __unused wait_result_t result)
{
	static char part[16384];
	static int wake;
	vfs_context_t ctx = vfs_context_kernel();
	vnode_t file = NULLVP;
	off_t at = 0;
	size_t size;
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
		if (up >= beat) {
			beat = up + 10;
			static int reports;
			if (up >= 60 + 60 * (uint64_t)reports && reports < 3) {
				extern void blade_wireless_report(const char *when);
				reports++;
				blade_wireless_report("later");
			}
			/* This processor's real speed while it works, since it started: the two counters tick together at 2304 MHz. */
			const uint64_t real = rdmsr64(0xe8), base = rdmsr64(0xe7);
			blade_say("blade-beat up %llu s, clock %llu, free %u MB, wired %u MB, cpu %llu MHz (ratio %llu)\n", (uint64_t)up,
			    (uint64_t)now, vm_page_free_count / 256, vm_page_wire_count / 256, base >> 20 ? (real >> 20) * 2304 / (base >> 20) : 0,
			    rdmsr64(0x198) >> 8 & 0xff);
		}
		bool wrote = false, last = blade_log_stop;
		while (error == 0 && (size = blade_log_take(part, sizeof(part))) != 0) {
			error = vn_rdwr(UIO_WRITE, file, part, (int)size, at, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), NULL,
			    vfs_context_proc(ctx));
			at += size;
			wrote = true;
		}
		if (wrote && error == 0) {
			(void)VNOP_FSYNC(file, MNT_WAIT, ctx);
			(void)VNOP_IOCTL(file, F_FULLFSYNC, (caddr_t)NULL, 0, ctx);
		}
		if (last) {
			break;
		}
		for (int i = 0; i < 20 && !blade_log_stop; i++) {
			(void)tsleep(&wake, PWAIT, "bladelog", hz / 10);
		}
	}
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
	thread_t thread;
	blade_log_open = true;
	if (kernel_thread_start(blade_log_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	} else {
		blade_log_open = false;
	}
	extern void blade_watch_start(void);
	blade_watch_start();
	extern void blade_gpu_test(void);
	blade_gpu_test();
	extern bool blade_gpu_publish(bool metal);
	extern void blade_screen_publish(bool metal);
	blade_screen_publish(blade_gpu_publish(blade_metal_may()));
#endif
}

/*
 * VM diagnosis (boot-arg blade-log=NAME,NAME...): programs whose file names begin so get OS_ACTIVITY_DT_MODE, and then
 * copy their own log to standard error, which trace.inc prints as blade-log lines.
 */
#include "darwin27/say.h"
static bool
blade_log_wanted(struct image_params *imgp)
{
	char names[128];
	const char *path = imgp->ip_strings, *name = names, *base;

	if (path == NULL || !PE_parse_boot_argn("blade-log", names, sizeof(names))) {
		return false;
	}
	base = strrchr(path, '/');
	base = base != NULL ? base + 1 : path;
	for (;;) {
		const char *end = strchr(name, ',');
		size_t size = end != NULL ? (size_t)(end - name) : strlen(name);
		if (size != 0 && strncmp(base, name, size) == 0) {
			return true;
		}
		if (end == NULL) {
			return false;
		}
		name = end + 1;
	}
}

#include "dark_apps.inc"

/*
 * Programs that only crash on this Mac, over and over, are not started (boot-arg blade-skip=NAME,NAME..., whole file names).
 * 20 December: modelmanagerd (Apple Intelligence's models, not for Intel) was killed for its memory every 1.3 s, each time
 * with a crash report; xprotectd and rapportd were killed by the signature check every 10 s. launchd tries again later.
 */
static bool
blade_skip_wanted(struct image_params *imgp)
{
	char names[128];
	const char *path = imgp->ip_strings, *name = names, *base;

	if (path == NULL || !PE_parse_boot_argn("blade-skip", names, sizeof(names))) {
		return false;
	}
	base = strrchr(path, '/');
	base = base != NULL ? base + 1 : path;
	for (;;) {
		const char *end = strchr(name, ',');
		size_t size = end != NULL ? (size_t)(end - name) : strlen(name);
		if (size != 0 && strlen(base) == size && strncmp(base, name, size) == 0) {
			return true;
		}
		if (end == NULL) {
			return false;
		}
		name = end + 1;
	}
}

#include <kern/ipc_mig.h>
extern mach_msg_return_t mach_msg_send_from_kernel_proper(mach_msg_header_t *msg, mach_msg_size_t send_size);
#include "lifs.inc"
#include "account_files.inc"
#ifdef BLADE_VM_DISK
#include "vm_account.inc"
#elif defined(BLADE_DESKTOP_REPORT)
#include "account.inc"
#endif
#ifdef BLADE_DESKTOP_REPORT
#include "boot_log.inc"
#include "ahead.inc"
#ifndef BLADE_VM_DISK
#include "gpu_files.inc"
#endif
#endif

/*
 * Files that switch off parts of the first setup, made just before the program that looks for them starts.
 * blade-skip-hello=1: Apple's own switch for Language Chooser's animated first screen, which needs Metal.
 * blade-setup-done=1: the mark that the first setup is finished, so loginwindow shows its login screen.
 */
static void
blade_setup_files(struct image_params *imgp)
{
	static const struct {
		const char *boot_arg, *program, *file;
	} files[] = {
		{"blade-skip-hello", "/Language Chooser", "/private/tmp/.skipHello"},
		{"blade-setup-done", "/loginwindow", "/private/var/db/.AppleSetupDone"},
	};
	const char *path = imgp->ip_strings, *base;

	if (path == NULL || (base = strrchr(path, '/')) == NULL) {
		return;
	}
#ifdef BLADE_DESKTOP_REPORT
#ifndef BLADE_VM_DISK
	blade_gpu_install();
#endif
	if (strcmp(base, "/WindowServer") == 0) {
		extern void blade_trackpad_report(void);
		blade_trackpad_report();
	}
#ifndef BLADE_VM_DISK
	if (strcmp(base, "/bluetoothd") == 0) {
		extern void blade_wireless_report(const char *when);
		blade_wireless_report("bluetoothd starts");
	}
#endif
#endif
#if defined(BLADE_VM_DISK) || defined(BLADE_DESKTOP_REPORT)
	if (strcmp(base, "/opendirectoryd") == 0) {
		blade_write_account();
#ifdef BLADE_DESKTOP_REPORT
		blade_login_ready();
#endif
	}
#endif
	for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
		int enabled = 0, error;
		vnode_t file;
		if (strcmp(base, files[i].program) != 0 ||
		    !PE_parse_boot_argn(files[i].boot_arg, &enabled, sizeof(enabled)) || !enabled) {
			continue;
		}
		error = vnode_open(files[i].file, O_CREAT | FWRITE, 0644, 0, &file, vfs_context_current());
		if (error == 0) {
			vnode_close(file, FWRITE, vfs_context_current());
		}
		blade_say("blade-setup %s (%d)\n", files[i].file, error);
	}
}

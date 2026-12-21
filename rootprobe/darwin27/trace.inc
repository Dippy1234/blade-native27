/* VM diagnosis (boot-arg blade-trace=NAME,NAME...): the files that programs whose names begin so ask for and the programs they start. */
#include <sys/proc_internal.h>
#include "darwin27/say.h"
static char blade_trace_names[128];
static int blade_trace_state;   /* 0: boot-arg not read yet, 1: off, 2: on */

static char blade_log_names[128];

static bool
blade_listed(struct proc *p, const char *name)
{
	for (;;) {
		const char *end = strchr(name, ',');
		size_t size = end != NULL ? (size_t)(end - name) : strlen(name);
		if (size != 0 && strncmp(proc_best_name(p), name, size) == 0) {
			return true;
		}
		if (end == NULL) {
			return false;
		}
		name = end + 1;
	}
}

/* What a program listed in blade-log writes to standard error (see log_env.inc). */
static void
blade_log(struct proc *p, unsigned int code, const syscall_arg_t *args)
{
	struct { user_addr_t base; user_size_t size; } part = { args[1], args[2] };
	unsigned int parts = 1;
	char text[500];
	size_t used = 0;

	if (!blade_listed(p, blade_log_names)) {
		return;
	}
	if (code == 121 || code == 412) {
		parts = (unsigned int)args[2];
	}
	for (unsigned int i = 0; i < parts && used < sizeof(text) - 1; i++) {
		if ((code == 121 || code == 412) && copyin(args[1] + i * sizeof(part), &part, sizeof(part)) != 0) {
			break;
		}
		size_t size = MIN(part.size, sizeof(text) - 1 - used);
		if (copyin(part.base, text + used, size) != 0) {
			break;
		}
		used += size;
	}
	for (size_t i = 0; i < used; i++) {
		if (text[i] < ' ') {
			text[i] = ' ';
		}
	}
	text[used] = 0;
	blade_say("blade-log %s[%d] %s\n", proc_best_name(p), proc_getpid(p), text);
}

static void
blade_trace(struct proc *p, unsigned int code, const syscall_arg_t *args, int error, const uint32_t *result)
{
	user_addr_t path;
	char text[200] = "";
	size_t length = 0;

	if (blade_trace_state == 0) {
		blade_trace_state = PE_parse_boot_argn("blade-trace", blade_trace_names, sizeof(blade_trace_names)) ? 2 : 1;
		if (PE_parse_boot_argn("blade-log", blade_log_names, sizeof(blade_log_names))) {
			blade_trace_state = 2;
		}
	}
	if (blade_trace_state != 2) {
		return;
	}
	if (code == 381 && args[1] == 0x5a && error == 0 && blade_listed(p, blade_log_names)) {
		/*
		 * AMFI's answer to what a program may take from its environment. libsystem_trace reads OS_ACTIVITY_DT_MODE only
		 * with bit 8 of it, which Apple's own programs do not get.
		 */
		uint64_t request[2];
		uint8_t flags;
		if (copyin(args[2], request, sizeof(request)) == 0 && copyin(request[1] + 1, &flags, 1) == 0) {
			flags |= 1;
			(void)copyout(&flags, request[1] + 1, 1);
			blade_say("blade-log %s[%d] development settings allowed\n", proc_best_name(p), proc_getpid(p));
		}
		return;
	}
	if ((code == 4 || code == 397 || code == 121 || code == 412) && args[0] == 2) {
		blade_log(p, code, args);
		return;
	}
	if (!blade_listed(p, blade_trace_names)) {
		return;
	}
	switch (code) {
	case 5: case 33: case 58: case 338: case 340: case 398: case 274:    /* open, access, readlink, stat, lstat, sysctlbyname */
		path = args[0];
		break;
	case 244: case 463: case 466: case 470:         /* posix_spawn, openat, faccessat, fstatat */
		path = args[1];
		break;
	case 2: case 7: case 66: case 400:              /* fork, wait4, vfork */
		path = 0;
		break;
	default:
		/* Any other call that fails: its number, error and first three arguments. */
		if (error != 0) {
			blade_say("blade-trace %s[%d] call %d error %d args %#llx %#llx %#llx\n", proc_best_name(p), proc_getpid(p),
			    (int)code, error, (unsigned long long)args[0], (unsigned long long)args[1], (unsigned long long)args[2]);
		}
		return;
	}
	if (path != 0 && copyinstr(path, text, sizeof(text), &length) != 0) {
		strlcpy(text, "(unreadable)", sizeof(text));
	}
	blade_say("blade-trace %s[%d] call %u error %d result %u %s\n", proc_best_name(p), proc_getpid(p), code, error,
	    result[0], text);
}

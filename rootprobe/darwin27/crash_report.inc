#include "darwin27/say.h"
/* The calling thread's user call chain, on one line. */
static void
blade_user_frames(proc_t p, uint64_t *state)
{
	uint64_t frame[2], at;
	char chain[512] = "";
	size_t used = 0;

	at = state[6];
	for (int i = 0; i < 24 && at != 0 && copyin(at, frame, sizeof(frame)) == 0 && frame[1] != 0; i++) {
		used += scnprintf(chain + used, sizeof(chain) - used, " %#llx", frame[1]);
		if (frame[0] <= at) {
			break;
		}
		at = frame[0];
	}
	blade_say("blade-frames %s[%d] %#llx%s\n", proc_best_name(p), proc_getpid(p), state[16], chain);
}

/* VM diagnosis (boot-arg blade-crash=1): why a process crashed and its user call chain. */
static void
blade_crash_report(proc_t p, int rv, int type, uint64_t code, uint64_t subcode)
{
	extern kern_return_t thread_getstatus(thread_t, int, thread_state_t, mach_msg_type_number_t *);
	uint64_t state[21] = {};
	mach_msg_type_number_t count = sizeof(state) / sizeof(natural_t);
	int enabled = 0;

	if (!PE_parse_boot_argn("blade-crash", &enabled, sizeof(enabled)) || !enabled ||
	    thread_getstatus(current_thread(), 4 /* x86_THREAD_STATE64 */, (thread_state_t)state, &count) != KERN_SUCCESS) {
		return;
	}
	blade_say("blade-crash %s[%d] signal %d exception %d code %#llx subcode %#llx reason %d %#llx\n", proc_best_name(p),
	    proc_getpid(p), WTERMSIG(rv), type, code, subcode, PROC_HAS_EXITREASON(p) ? (int)p->p_exit_reason->osr_namespace : 0,
	    PROC_HAS_EXITREASON(p) ? (uint64_t)p->p_exit_reason->osr_code : 0);
	if (PROC_HAS_EXITREASON(p)) {
		const char *text = exit_reason_get_string_desc(p->p_exit_reason);
		blade_say("blade-why %s[%d] %s\n", proc_best_name(p), proc_getpid(p), text ? text : "no text");
	}
	blade_user_frames(p, state);
}

/* Boot-arg blade-exits=1: every program's end. One that gives up quietly leaves no crash report. */
static void
blade_exit_report(proc_t p, int rv)
{
	extern kern_return_t thread_getstatus(thread_t, int, thread_state_t, mach_msg_type_number_t *);
	uint64_t state[21] = {};
	mach_msg_type_number_t count = sizeof(state) / sizeof(natural_t);
	int enabled = 0;

	if (!PE_parse_boot_argn("blade-exits", &enabled, sizeof(enabled)) || !enabled) {
		return;
	}
	blade_say("blade-exit %s[%d] status %d signal %d parent %d\n", proc_best_name(p), proc_getpid(p), WEXITSTATUS(rv),
	    WTERMSIG(rv), proc_ppid(p));
	if (rv != 0 &&
	    thread_getstatus(current_thread(), 4 /* x86_THREAD_STATE64 */, (thread_state_t)state, &count) == KERN_SUCCESS) {
		blade_user_frames(p, state);
	}
}

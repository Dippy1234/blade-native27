/*
 * Every IOKit open a security policy refuses (Sandbox, AMFI), so a program that gives up after one can be explained.
 * Included in security/mac_iokit.c.
 */
#include <sys/proc.h>
extern void blade_say(const char *format, ...);

static void
blade_iokit_refused(const char *check, unsigned int type, int error)
{
	if (error != 0) {
		proc_t p = current_proc();
		blade_say("blade-deny %s[%d] %s type %u error %d\n", p ? proc_best_name(p) : "?", p ? proc_getpid(p) : -1, check,
		    type, error);
	}
}

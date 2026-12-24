// debug.blade_idle: how deeply an idle processor may rest (deep_idle.h), 0 to 4; at the start the boot argument blade-idle, or 0.
// debug.blade_power: counters of the processor's own energy and rest, as numbers in a row, for the administrator only (Intel's energy counters
// can give away secrets to other programs): time stamp, units, energy of package, cores, graphics, memory, whole laptop; package rest C2 C3 C6 C7
// C8 C9 C10; the firmware's limit of rest (0xe2). ~0: this chip has no such counter. Nothing here writes a register.
// debug.blade_gpu_rest: 1 lets the graphics part sleep when it has no work (gpu_rest.inc); at the start the boot argument blade-gpu-rest, or 0. debug.blade_gpu_rest_look: asked, on,
// time asleep in 1.28 us, state now, naps, settings lost, longest wake in us, hangs.
// debug.blade_gpu_use, for everybody (apps/blade-monitor): ns the graphics chip had work since the start, ns now, bytes of memory it holds, 0.
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kauth.h>
#include <sys/sysctl.h>

extern int rdmsr64_carefully(uint32_t msr, uint64_t *value);
extern unsigned int blade_idle_level, blade_idle_can;

static int
blade_idle_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	int value = (int)blade_idle_level, changed = 0;
	const int error = sysctl_io_number(req, value, sizeof(value), &value, &changed);

	if (error || !changed) {
		return error;
	}
	if (value < 0 || value > 4) {
		return EINVAL;
	}
	blade_idle_level = (unsigned int)value;
	return 0;
}
SYSCTL_PROC(_debug, OID_AUTO, blade_idle, CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_idle_sysctl, "I", "rest of an idle processor");
SYSCTL_UINT(_debug, OID_AUTO, blade_idle_can, CTLFLAG_RD | CTLFLAG_LOCKED, &blade_idle_can, 0, "1: deep rest works, 2: this processor has none");

static int
blade_power_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	static const uint32_t counters[] = { 0x10, 0x606, 0x611, 0x639, 0x641, 0x619, 0x64d, 0x60d, 0x3f8, 0x3f9, 0x3fa, 0x630, 0x631, 0x632, 0xe2 };
	uint64_t values[sizeof(counters) / sizeof(counters[0])];

	if (!kauth_cred_issuser(kauth_cred_get())) {
		return EPERM;
	}
	if (req->newptr) {
		return EPERM;
	}
	for (unsigned i = 0; i < sizeof(counters) / sizeof(counters[0]); i++) {
		if (rdmsr64_carefully(counters[i], &values[i])) {
			values[i] = ~0ULL;
		}
	}
	return SYSCTL_OUT(req, values, sizeof(values));
}
SYSCTL_PROC(_debug, OID_AUTO, blade_power, CTLTYPE_OPAQUE | CTLFLAG_RD | CTLFLAG_LOCKED, 0, 0, blade_power_sysctl, "S,blade_power", "energy and rest counters");

extern void blade_gpu_rest_ask(unsigned int level);
extern void blade_gpu_rest_look(uint64_t out[8]);

static int
blade_gpu_rest_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	uint64_t now[8];
	int value, changed = 0;

	blade_gpu_rest_look(now);
	value = (int)now[0];
	const int error = sysctl_io_number(req, value, sizeof(value), &value, &changed);
	if (error || !changed) {
		return error;
	}
	if (value < 0 || value > 2) {
		return EINVAL;
	}
	blade_gpu_rest_ask((unsigned int)value);
	return 0;
}
SYSCTL_PROC(_debug, OID_AUTO, blade_gpu_rest, CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_gpu_rest_sysctl, "I", "sleep of the graphics part");

static int
blade_gpu_rest_look_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	uint64_t now[8];

	if (req->newptr) {
		return EPERM;
	}
	blade_gpu_rest_look(now);
	return SYSCTL_OUT(req, now, sizeof(now));
}
SYSCTL_PROC(_debug, OID_AUTO, blade_gpu_rest_look, CTLTYPE_OPAQUE | CTLFLAG_RD | CTLFLAG_LOCKED, 0, 0, blade_gpu_rest_look_sysctl, "S,blade_rest", "");

extern void blade_gpu_use_look(uint64_t out[4]);

static int
blade_gpu_use_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	uint64_t now[4];

	if (req->newptr) {
		return EPERM;
	}
	blade_gpu_use_look(now);
	return SYSCTL_OUT(req, now, sizeof(now));
}
SYSCTL_PROC(_debug, OID_AUTO, blade_gpu_use, CTLTYPE_OPAQUE | CTLFLAG_RD | CTLFLAG_LOCKED, 0, 0, blade_gpu_use_sysctl, "S,blade_use", "work of the graphics chip");

extern void blade_screen_rest_ask(unsigned int level);
extern void blade_screen_rest_look(uint64_t out[8]);

// debug.blade_screen_rest: 1 lets the memory rest between two refills of the screen's buffer (supply.inc), 2 also stops reading the picture while the
// screen is dark (screen_rest.inc); 0 at every start. _look: asked, deepest level, ran dry, pictures, gave up, times dark, its time in us, dark now.
static int
blade_screen_rest_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	uint64_t now[8];
	int value, changed = 0;

	blade_screen_rest_look(now);
	value = (int)now[0];
	const int error = sysctl_io_number(req, value, sizeof(value), &value, &changed);
	if (error || !changed) {
		return error;
	}
	if (value < 0 || value > 2) {
		return EINVAL;
	}
	blade_screen_rest_ask((unsigned int)value);
	return 0;
}
SYSCTL_PROC(_debug, OID_AUTO, blade_screen_rest, CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_screen_rest_sysctl, "I", "rest of the screen's supply");

static int
blade_screen_rest_look_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	uint64_t now[8];

	if (req->newptr) {
		return EPERM;
	}
	blade_screen_rest_look(now);
	return SYSCTL_OUT(req, now, sizeof(now));
}
SYSCTL_PROC(_debug, OID_AUTO, blade_screen_rest_look, CTLTYPE_OPAQUE | CTLFLAG_RD | CTLFLAG_LOCKED, 0, 0, blade_screen_rest_look_sysctl, "S,blade_screen", "");

// debug.blade_panel_direct 1: the laptop's screen shows macOS's own pictures without a copy (flip.inc). 0 at every start.
extern unsigned int blade_panel_direct;
SYSCTL_UINT(_debug, OID_AUTO, blade_panel_direct, CTLFLAG_RW | CTLFLAG_LOCKED, &blade_panel_direct, 0, "pictures of the laptop's screen without a copy");
// debug.blade_early_done 1: macOS may begin its next picture while the graphics chip still draws the last (flip.inc; not together with the one above). 0 at every start.
extern unsigned int blade_early_done;
SYSCTL_UINT(_debug, OID_AUTO, blade_early_done, CTLFLAG_RW | CTLFLAG_LOCKED, &blade_early_done, 0, "the next picture may begin while the chip draws the last");

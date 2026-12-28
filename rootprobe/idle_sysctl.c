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
#include <sys/proc.h>
#include <sys/sysctl.h>
#include <kern/locks.h>
#include <pexpert/pexpert.h>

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
// screen is dark (screen_rest.inc); 3 does both, but only while it is dark; at the start the boot argument blade-screen-rest, or 0. _look: asked, deepest level, ran dry, pictures, gave up, times dark, its time in us, dark now.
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
	if (value < 0 || value > 3) {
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
// debug.blade_early_done 1 (or 100 to 5000: after so many microseconds; without sudo): macOS may begin its next picture while the graphics chip still draws the last (flip.inc; not together with the one above). 0 at every start.
extern unsigned int blade_early_done;
SYSCTL_UINT(_debug, OID_AUTO, blade_early_done, CTLFLAG_RW | CTLFLAG_ANYBODY | CTLFLAG_LOCKED, &blade_early_done, 0, "the next picture may begin while the chip draws the last");

// debug.blade_dark_pictures: while the laptop's screen is dark macOS gets a picture back only after so many milliseconds (flip.inc); 0: as fast as when lit.
extern unsigned int blade_dark_pictures;
SYSCTL_UINT(_debug, OID_AUTO, blade_dark_pictures, CTLFLAG_RW | CTLFLAG_LOCKED, &blade_dark_pictures, 0, "ms for each picture while the screen is dark");

// debug.blade_rest_why (root, only reads): what keeps the chip from deeper rest (rest_why.h): count of words, count of devices, the touch controller's wait, words, devices.
#include "rest_why.h"
extern vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
static vm_offset_t rest_bus0, rest_page;
static uint32_t
rest_at(uint32_t place, uint32_t offset)
{
	return *(volatile uint32_t *)((place >> 20 ? rest_page : rest_bus0 + (place & 0xff000)) + (offset & 0xffc));
}
static vm_offset_t rest_power;
static int
rest_ready(void)
{
	if (!rest_bus0) {
		rest_bus0 = ml_io_map(REST_PCI, 0x100000);
	}
	if (!rest_bus0 || rest_at(0, 0) != REST_HOST) {
		return ENOTSUP;
	}
	return rest_power || (rest_power = ml_io_map(REST_POWER, 0x2000)) ? 0 : ENOMEM;
}
// The touch controller's register, if it is there, awake and answers; after rest_ready()
static volatile uint32_t *
rest_touch_at(void)
{
	static vm_offset_t page;
	uint32_t found[7];
	if (!rest_device(REST_TOUCH, rest_at, found) || found[1] != REST_TOUCH_ID || (found[3] != 0xffffffff && (found[3] & 3)) || !(rest_at(REST_TOUCH, 4) & 2)) {
		return NULL;
	}
	const uint32_t low = rest_at(REST_TOUCH, 0x10);
	const uint64_t base = (low & ~0xfu) | ((low & 6) == 4 ? (uint64_t)rest_at(REST_TOUCH, 0x14) << 32 : 0);
	if (!page && base) {
		page = ml_io_map(base, 4096);
	}
	return page ? (volatile uint32_t *)(page + REST_TOUCH_WAIT) : NULL;
}
static int
blade_rest_why_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	static uint32_t out[REST_OUT];
	static vm_offset_t pages[2];
	static uint32_t pages_bus[2];
	static int busy;

	if (!kauth_cred_issuser(kauth_cred_get()) || req->newptr) {
		return EPERM;
	}
	if (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE)) {
		return EBUSY;
	}
	int error = rest_ready();
	if (!error) {
		uint32_t n = 0;
		memset(out, 0, sizeof(out));
		out[0] = REST_WORDS;
		for (uint32_t i = 0; i < REST_WORDS; i++) {
			out[3 + i] = *(volatile uint32_t *)(rest_power + rest_words[i]);
		}
		for (uint32_t f = 0; f < 256 && n < REST_DEVICES; f++) {
			n += (uint32_t)rest_device(f << 12, rest_at, &out[3 + REST_WORDS + n * 7]);
		}
		// behind the SSD's and the Wi-Fi's port; never the NVIDIA chip, which may be without power
		static const uint32_t ports[2] = { 0x30000, 0xe0000 };
		for (uint32_t i = 0; i < 2 && n < REST_DEVICES; i++) {
			const uint32_t bus = rest_at(ports[i], 0x18) >> 8 & 0xff;
			if (rest_at(ports[i], 0) == 0xffffffff || !bus || bus == 0xff) {
				continue;
			}
			if (pages_bus[i] != bus) {
				pages[i] = ml_io_map(REST_PCI + ((vm_offset_t)bus << 20), 4096);
				pages_bus[i] = pages[i] ? bus : 0;
			}
			if (pages_bus[i]) {
				rest_page = pages[i];
				n += (uint32_t)rest_device(bus << 20, rest_at, &out[3 + REST_WORDS + n * 7]);
			}
		}
		out[1] = n;
		volatile uint32_t *const touch = rest_touch_at();
		out[2] = touch ? *touch : 0xffffffff;
		error = SYSCTL_OUT(req, out, sizeof(out));
	}
	__atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
	return error;
}
SYSCTL_PROC(_debug, OID_AUTO, blade_rest_why, CTLTYPE_OPAQUE | CTLFLAG_RD | CTLFLAG_LOCKED, 0, 0, blade_rest_why_sysctl, "S,blade_why", "what keeps the chip awake");

// debug.blade_rest_try (root, a trial, only while the screen is dark; its light ends it): bits 0 to 22: the power controller does not wait for this part's
// wish (its register 0x1b0c, order of rest_words); bit 24: the touch controller is told to be patient; bit 25: the Wi-Fi card lets
// its link rest (L1; its driver switches that off). 0: as before.
// bit 26: the Thunderbolt ports and their controller rest, bit 27: the USB-C ports' USB controller too (rest_ports.h), if nothing is plugged in.
enum { TRY_WISHES = 0x7fffff, TRY_TOUCH = 1 << 24, TRY_WIFI = 1 << 25, TRY_THUNDER = 1 << 26, TRY_USBC = 1 << 27, REST_WIFI = 0x27238086 };
extern unsigned int blade_screen_is_dark(void);          // backlight.inc
static uint32_t rest_tried, rest_ignored_before;
static lck_grp_t *rest_group;
static lck_mtx_t *rest_lock;
#include "rest_ports.h"
extern void IOSleep(unsigned int milliseconds);
static struct rest_ports_state rest_ports_are;
static uint32_t rest_ports_were[PORTS_ALL];
static void
rest_ports_write(uint32_t place, uint32_t offset, uint32_t value)
{
	*(volatile uint32_t *)(rest_bus0 + (place & 0xff000) + (offset & 0xffc)) = value;
}
static volatile uint32_t *
rest_ports_usb(void)
{
	static vm_offset_t page;
	static uint64_t base;
	const uint32_t place = rest_ports[PORTS_USB].place, low = rest_at(place, 0x10);
	const uint64_t now = (low & ~0xfu) | ((low & 6) == 4 ? (uint64_t)rest_at(place, 0x14) << 32 : 0);
	if (!(rest_at(place, 4) & 2) || !now || low == 0xffffffff || (base && now != base)) {
		return NULL;
	}
	if (!page) {
		base = now;
		page = ml_io_map(base, 4096);
	}
	return (volatile uint32_t *)page;
}
static const struct rest_ports_io rest_ports_io = { rest_at, rest_ports_write, rest_ports_usb, IOSleep };
static void
rest_set(uint32_t want)                                  // with rest_lock
{
	volatile uint32_t *const ignore = (volatile uint32_t *)(rest_power + 0x1b0c);
	volatile uint32_t *touch;

	if ((rest_tried & ~want) & (TRY_THUNDER | TRY_USBC)) {
		rest_ports_up(&rest_ports_are, &rest_ports_io);
	}
	if (want & (TRY_THUNDER | TRY_USBC)) {
		rest_ports_down(&rest_ports_are, &rest_ports_io, (want & TRY_THUNDER ? 7 : 0) | (want & TRY_USBC ? 8 : 0));
		memcpy(rest_ports_were, rest_ports_are.says, sizeof(rest_ports_were));
	}
	if (!rest_tried) {
		rest_ignored_before = *ignore;
	}
	*ignore = rest_ignored_before | (want & TRY_WISHES);
	(void)*ignore;
	if (((want ^ rest_tried) & TRY_TOUCH) && (touch = rest_touch_at())) {
		rest_touch(touch, (want & TRY_TOUCH) != 0);
	}
	if ((want ^ rest_tried) & TRY_WIFI) {
		static vm_offset_t page;
		static uint32_t page_bus;
		const uint32_t bus = rest_at(0xe0000, 0x18) >> 8 & 0xff;
		if (!page && bus && bus != 0xff && (page = ml_io_map(REST_PCI + ((vm_offset_t)bus << 20), 4096))) {
			page_bus = bus;
		}
		if (page && page_bus == bus) {
			const vm_offset_t other = rest_page;            // blade_rest_why uses it too, but only one of the two runs at a time (sleep_why.sh)
			rest_page = page;
			const uint32_t link = rest_at(bus << 20, 0) == REST_WIFI ? rest_link(bus << 20, rest_at) : 0;
			rest_page = other;
			if (link) {
				volatile uint16_t *const control = (volatile uint16_t *)(page + link);
				*control = (uint16_t)((*control & ~2) | (want & TRY_WIFI ? 2 : 0));
			}
		}
	}
	rest_tried = want;
}
void blade_rest_lit(void);
void
blade_rest_lit(void)                                     // backlight.inc: the screen is lit
{
	if (rest_lock) {
		lck_mtx_lock(rest_lock);
		if (rest_tried) {
			rest_set(0);
		}
		lck_mtx_unlock(rest_lock);
	}
}
static int
rest_ask(uint32_t want)
{
	int error = rest_ready();

	if (error) {
		return error;
	}
	if (!rest_lock) {
		static int once;
		if (__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
			return EBUSY;
		}
		rest_group = lck_grp_alloc_init("blade-rest", LCK_GRP_ATTR_NULL);
		__atomic_store_n(&rest_lock, lck_mtx_alloc_init(rest_group, LCK_ATTR_NULL), __ATOMIC_RELEASE);
	}
	lck_mtx_lock(rest_lock);
	if (want && !blade_screen_is_dark()) {
		error = EBUSY;                           // under the lock: the light coming on waits for it and then ends the trial
	} else {
		rest_set(want);
	}
	lck_mtx_unlock(rest_lock);
	return error;
}
// The touch screen (21) and the Wi-Fi port (1): enough for the deep states, measured 28 December 2026. screen_dark.inc
int blade_rest_dark(void);
int
blade_rest_dark(void)
{
	return rest_ask(1 << 21 | 1 << 1 | TRY_WIFI);
}
extern unsigned int blade_dark_alone(void);
static int
blade_dark_alone_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	return sysctl_io_number(req, (int)blade_dark_alone(), sizeof(int), NULL, NULL);
}
// CTLFLAG_KERN: without it sysctl_root() answers a driver EPERM (kernel zcjl28mx: the fan never heard of the lid).
SYSCTL_PROC(_debug, OID_AUTO, blade_dark_alone, CTLTYPE_INT | CTLFLAG_RD | CTLFLAG_KERN | CTLFLAG_LOCKED, 0, 0, blade_dark_alone_sysctl, "I", "0 lit, 1 dark, 2 dark under a closed lid");
extern unsigned int blade_dark_off;
SYSCTL_UINT(_debug, OID_AUTO, blade_dark_off, CTLFLAG_RW | CTLFLAG_LOCKED, &blade_dark_off, 0, "seconds until a dark screen is really off");
static int
blade_rest_try_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	int value = (int)rest_tried, changed = 0;
	int error = sysctl_io_number(req, value, sizeof(value), &value, &changed);

	if (error || !changed) {
		return error;
	}
	if (!kauth_cred_issuser(kauth_cred_get())) {
		return EPERM;
	}
	if ((uint32_t)value & ~(uint32_t)(TRY_WISHES | TRY_TOUCH | TRY_WIFI | TRY_THUNDER | TRY_USBC)) {
		return EINVAL;
	}
	return rest_ask((uint32_t)value);
}
SYSCTL_PROC(_debug, OID_AUTO, blade_rest_try, CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_rest_try_sysctl, "I", "dark screen: whose wishes the power controller overlooks");

// debug.blade_rest_ports (root, only reads): the four of rest_ports.h: as they went to rest, as they are; the longest waits the processor accepts for C8, C9, C10
// (MSR 0x633 to 0x635, bit 15: in force), the switches of the deep states (0xe2).
extern int rdmsr64_carefully(uint32_t msr, uint64_t *value);
static int
blade_rest_ports_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	static const uint32_t which[4] = { 0x633, 0x634, 0x635, 0xe2 };
	uint32_t out[PORTS_ALL * 3 + 4];

	if (!kauth_cred_issuser(kauth_cred_get()) || req->newptr) {
		return EPERM;
	}
	for (int i = 0; i < PORTS_ALL; i++) {
		out[i] = rest_ports_were[i];
		out[PORTS_ALL + i] = rest_ports_are.says[i];
		out[PORTS_ALL * 2 + 4 + i] = rest_ports_are.given[i];
	}
	for (int i = 0; i < 4; i++) {
		uint64_t v = 0;
		out[PORTS_ALL * 2 + i] = rdmsr64_carefully(which[i], &v) ? 0xffffffff : (uint32_t)v;
	}
	return SYSCTL_OUT(req, out, sizeof(out));
}
SYSCTL_PROC(_debug, OID_AUTO, blade_rest_ports, CTLTYPE_OPAQUE | CTLFLAG_RD | CTLFLAG_LOCKED, 0, 0, blade_rest_ports_sysctl, "S,blade_ports", "the resting USB-C part");

// debug.blade_screen_deep (root, a trial, only while the screen is dark; screen_deep.inc): 1, 3, 7, or 0. debug.blade_screen_deep_file: the firmware goes in,
// what the chip says comes out.
extern int blade_screen_deep_file(const uint8_t *file, uint32_t size), blade_screen_deep_ask(uint32_t level);
extern void blade_screen_deep_look(uint32_t out[56]);
static int
blade_screen_deep_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	uint32_t now[56];
	int value, changed = 0;

	if (!kauth_cred_issuser(kauth_cred_get())) {
		return EPERM;
	}
	blade_screen_deep_look(now);
	value = (int)(now[0] & 7);
	const int error = sysctl_io_number(req, value, sizeof(value), &value, &changed);
	return error || !changed ? error : value < 0 ? EINVAL : blade_screen_deep_ask((uint32_t)value);
}
SYSCTL_PROC(_debug, OID_AUTO, blade_screen_deep, CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_screen_deep_sysctl, "I", "dark screen: its chip may rest");
static int
blade_screen_deep_file_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	uint32_t now[56];
	static uint8_t file[0x6000];
	static int busy;

	if (!kauth_cred_issuser(kauth_cred_get())) {
		return EPERM;
	}
	if (!req->newptr) {
		blade_screen_deep_look(now);
		return SYSCTL_OUT(req, now, sizeof(now));
	}
	if (req->newlen < 1024 || req->newlen > sizeof(file)) {
		return EINVAL;
	}
	if (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE)) {
		return EBUSY;
	}
	int error = SYSCTL_IN(req, file, req->newlen);
	if (!error) {
		error = blade_screen_deep_file(file, (uint32_t)req->newlen);
	}
	__atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
	return error;
}
SYSCTL_PROC(_debug, OID_AUTO, blade_screen_deep_file, CTLTYPE_OPAQUE | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_screen_deep_file_sysctl, "S,blade_deep", "the screen chip's firmware and answers");

/* debug.blade_prof: darwin27/watch.inc measures. Only with the boot-arg blade-prof=1. */
extern int blade_prof_begin(int seconds);
extern bool blade_prof_result(const void **head, const void **notes, size_t *size);
static int
blade_prof_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(oidp, arg1, arg2)
	uint32_t allowed = 0;
	const void *head, *notes;
	size_t size;
	int seconds = 0, error;

	if (!PE_parse_boot_argn("blade-prof", &allowed, sizeof(allowed)) || !allowed) {
		return ENOTSUP;
	}
	if (req->newptr != USER_ADDR_NULL) {
		error = SYSCTL_IN(req, &seconds, sizeof(seconds));
		return error ? error : blade_prof_begin(seconds);
	}
	if (!blade_prof_result(&head, &notes, &size)) {
		return EBUSY;
	}
	error = SYSCTL_OUT(req, head, 16);
	return error || !size ? error : SYSCTL_OUT(req, notes, size);
}
SYSCTL_PROC(_debug, OID_AUTO, blade_prof, CTLTYPE_OPAQUE | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_prof_sysctl, "S,blade_prof", "where the kernel spends its time");

// debug.blade_speed: the processor's highest speed in 100 MHz * 1000 + how much to save (0 to 255). 43128 = up to 4.3 GHz, balanced. Until the next start.
extern int blade_speed_now(void), blade_speed_set(int value);
extern unsigned int blade_speed_auto;
static int
blade_speed_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	int value = blade_speed_now(), changed = 0;
	const int error = sysctl_io_number(req, value, sizeof(value), &value, &changed);

	if (error || !changed) {
		return error;
	}
	const unsigned int was = blade_speed_auto;
	blade_speed_auto = 0;                           // first: it must not overrule what is asked for by hand
	const int refused = blade_speed_set(value);
	if (refused) {
		blade_speed_auto = was;
	}
	return refused;
}
SYSCTL_PROC(_debug, OID_AUTO, blade_speed, CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_LOCKED, 0, 0, blade_speed_sysctl, "I", "highest speed and thrift of the processor");
// debug.blade_speed_auto 1: the kernel chooses the speed (darwin27/speed_auto.h).
SYSCTL_UINT(_debug, OID_AUTO, blade_speed_auto, CTLFLAG_RW | CTLFLAG_LOCKED, &blade_speed_auto, 0, "1: the speed follows the work, the heat and the charger");

// hw.optional.arm64, for Apple's Installer alone: packages for ARM Macs ask it whether ARM programs run here, and they do (our translator). For every other
// program the name stays unknown, as on any Intel Mac: a program that is Intel itself must not take this for an ARM processor. ARM programs get theirs from the translator.
SYSCTL_DECL(_hw_optional);
static int
blade_arm64_sysctl SYSCTL_HANDLER_ARGS
{
#pragma unused(arg1, arg2, oidp)
	char name[32] = "";

	proc_selfname(name, sizeof(name));
	if (strcmp(name, "Installer") != 0 && strcmp(name, "installer") != 0) {
		return ENOENT;
	}
	return sysctl_io_number(req, 1, sizeof(int), NULL, NULL);
}
SYSCTL_PROC(_hw_optional, OID_AUTO, arm64, CTLTYPE_INT | CTLFLAG_RD | CTLFLAG_LOCKED | CTLFLAG_MASKED, 0, 0, blade_arm64_sysctl, "I", "ARM programs run here (told to the Installer)");

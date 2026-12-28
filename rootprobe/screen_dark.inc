/*
 * A screen that has been dark for a while is switched really off (screen_deep.inc, screen_off.inc), and the chip no longer waits for the touch screen's and
 * the Wi-Fi port's wishes (idle_sysctl.c): laptop 11.8 W before, about 7 W then (28 December 2026). Any key lights it again: blade_screen_power(true).
 * debug.blade_dark_off: after so many seconds; 0: never. Not in Diagnose Mode. Without the firmware file on the Preboot volume (cs4k.h) all stays as it was.
 */
extern "C" unsigned int blade_dark_off;
unsigned int blade_dark_off = 20;
extern "C" bool blade_display_file(uint8_t *to, size_t size);   // cs4k.h
extern "C" int blade_rest_dark(void);                           // idle_sysctl.c
extern "C" void blade_apps_dark(void), blade_apps_lit(void);   // darwin27/dark_apps.inc: the moving screen saver pauses
#include "dark_record.inc"
enum : uint32_t { DARK_STEP = 5, DARK_FILE = 19760 };
struct blade_dark_state { uint32_t slept, seconds, pause, failed; bool file; };
static blade_dark_state blade_dark_is;
static blade_dark_record blade_dark_was;

// Every DARK_STEP seconds.
static void
blade_dark_step(blade_dark_state &s)
{
	if (!blade_bl_dark || !blade_dark_off || s.slept != blade_bl_slept) {
		s.slept = blade_bl_slept;
		s.seconds = s.pause = 0;
		return;
	}
	s.seconds += DARK_STEP;
	if (s.pause) {
		s.pause--;
		return;
	}
	if (s.seconds < blade_dark_off || blade_deep_now || s.failed >= 3) {
		return;
	}
	if (!s.file) {
		uint8_t *const file = (uint8_t *)IOMallocData(DARK_FILE);
		s.file = file && blade_display_file(file, DARK_FILE) && blade_screen_deep_file(file, DARK_FILE) == 0;
		if (file) {
			IOFreeData(file, DARK_FILE);
		}
		if (!s.file) {
			blade_say("blade-dark: no display firmware, the screen only goes dark\n");
			s.failed = 3;
			return;
		}
	}
	const int error = blade_screen_deep_ask(DEEP_ALLOW | DEEP_SUPPLIES | DEEP_OFF);
	if (error == EBUSY) {                           // an outside monitor, or a key just now
		s.pause = 60 / DARK_STEP;
	} else if (error) {
		s.failed++;
		blade_say("blade-dark: the screen was not switched off (%d, step %u)\n", error, blade_off_said[0]);
	} else {
		(void)blade_rest_dark();
	}
}

// Only while the screen is really off: with an outside monitor the owner may be looking at a film there.
static void
blade_dark_after(void)
{
	const bool off = blade_bl_dark && blade_deep_now;

	if (off) {
		blade_apps_dark();
	} else {
		blade_apps_lit();
	}
	blade_dark_note(blade_dark_was, off, DARK_STEP);
}

static void
blade_dark_thread(void *, wait_result_t)
{
	for (;;) {
		IOSleep(DARK_STEP * 1000);
		blade_dark_step(blade_dark_is);
		blade_dark_after();
	}
}

static void
blade_dark_start(void)
{
	thread_t thread;
	char text[8];

	if (PE_parse_boot_argn("-v", text, sizeof(text))) {
		blade_dark_off = 0;
	}
	if (blade_bl_lock && kernel_thread_start(blade_dark_thread, nullptr, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
}

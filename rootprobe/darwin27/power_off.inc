/*
 * Shutdown and restart on the laptop. The last unmount covers the Data volume, where boot_log.inc keeps a file open, so that
 * is closed first. If the kernel still does not get to the end, the screen says where it waits, the disks are synced and the
 * power goes off anyway. Included in kern_shutdown.c.
 */
#ifndef BLADE_VM_DISK
#include <i386/pio.h>
#include <pexpert/pexpert.h>
extern void blade_say(const char *format, ...);
extern void blade_log_close(void);
extern void blade_metal_good(void);
extern void blade_screen_home(void);
extern void blade_thread_chain(thread_t thread, char *chain, size_t size);
extern uint32_t blade_power_port(void);
extern void initialize_screen(PE_Video *info, unsigned int op);

extern size_t blade_log_tail(char *part, size_t size);
static thread_t blade_down_thread;

/* Boot-arg blade-console=1 (Apple's Recovery on the stick): no log file, so at the end the screen keeps the last lines and
 * the computer stays on instead of restarting. Hold the power button to switch off. */
static bool
blade_down_hold(void)
{
	static int hold = -1;
	if (hold < 0) {
		int value = 0;
		hold = PE_parse_boot_argn("blade-console", &value, sizeof(value)) && value;
	}
	return hold;
}
static uint32_t blade_down_port;
static bool blade_down_halt;
static volatile UInt32 blade_down_power;        /* set by the one thread that goes on to switch off */

static void
blade_down_wait(int seconds, bool until_power)
{
	static int never;
	while (seconds-- > 0 && !(until_power && blade_down_power)) {
		(void)tsleep(&never, PWAIT, "bladedown", hz);
	}
}

static void
blade_down_stuck(__unused void *parameter, __unused wait_result_t result)
{
	char chain[400] = "";

	blade_down_wait(45, true);
	if (!blade_down_power) {
		blade_thread_chain(blade_down_thread, chain, sizeof(chain));
		printf("Blade Native 27: shutdown is stuck at%s\nSaving and switching off.\n", chain);
		sync((proc_t)NULL, (void *)NULL, (int *)NULL);
		blade_down_wait(5, true);
		if (OSCompareAndSwap(0, 1, &blade_down_power)) {
			host_reboot(host_priv_self(), blade_down_halt ? HOST_REBOOT_HALT : 0);
		}
	}
	thread_terminate(current_thread());
}

/* The chipset itself, when the ACPI driver did not do it. This laptop's _S5 is 7. */
static void
blade_down_last(__unused void *parameter, __unused wait_result_t result)
{
	blade_down_wait(75, true);
	blade_down_wait(25, false);
	printf("Blade Native 27: the ACPI driver did not finish, using the chipset (%#x)\n", blade_down_port);
	blade_down_wait(1, false);
	if (!blade_down_halt) {
		outb(0xcf9, 0x02);
		outb(0xcf9, 0x06);
	} else if (blade_down_port) {
		uint16_t value = (uint16_t)((inw((i386_ioport_t)blade_down_port) & ~0x3c00) | 7 << 10);
		outw((i386_ioport_t)blade_down_port, value);
		outw((i386_ioport_t)blade_down_port, (uint16_t)(value | 1 << 13));
	}
	thread_terminate(current_thread());
}

static void
blade_down_begin(int howto)
{
	thread_t thread;

	blade_down_thread = current_thread();
	blade_down_halt = (howto & (RB_HALT | RB_UPSDELAY)) != 0;
	blade_down_port = blade_power_port();
	blade_metal_good();
	blade_say("blade-shutdown begins: %s, port %#x\n", blade_down_halt ? "off" : "restart", blade_down_port);
	if (blade_down_hold()) {
		return;
	}
	if (kernel_thread_start(blade_down_stuck, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
	if (kernel_thread_start(blade_down_last, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
}

/* Every program is gone. From here the text goes to the screen. */
static void
blade_down_unmount(void)
{
	blade_say("blade-shutdown programs ended, last unmount next\n");
	blade_log_close();
	blade_screen_home();
	if (blade_down_hold() || ((const boot_args *)PE_state.bootArgs)->Video.v_display != GRAPHICS_MODE) {   /* else the logo of the start is there again */
		initialize_screen(NULL, kPETextMode);
		initialize_screen(NULL, kPEAcquireScreen);
	}
	printf("Blade Native 27: closing the disks\n");
	if (blade_down_hold()) {
		static char tail[6000];
		size_t n = blade_log_tail(tail, sizeof(tail) - 1), start = 0;
		tail[n] = 0;
		while (start < n && tail[start] != '\n') {
			start++;     /* from the first whole line */
		}
		printf("Blade Native 27: the last diagnostic lines before the %s:\n%s\n", blade_down_halt ? "power off" : "restart",
		    tail + (start < n ? start + 1 : n));
	}
}

static void
blade_down_off(void)
{
	printf("Blade Native 27: disks closed, power %s\n", blade_down_halt ? "off" : "restart");
	if (blade_down_hold()) {
		printf("Blade Native 27: staying on so the lines above can be read (blade-console=1). Hold the power button to switch off.\n");
		for (;;) {
			blade_down_wait(3600, false);
		}
	}
	while (!OSCompareAndSwap(0, 1, &blade_down_power)) {
		blade_down_wait(60, false);             /* the other thread is already doing it */
	}
}
#else
#define blade_down_begin(howto) do { } while (0)
#define blade_down_unmount()    do { } while (0)
#define blade_down_off()        do { } while (0)
#endif

// Into a copy of osfmk/i386/pmCPU.c (tools/root_mount.py). Interrupts are off on entry and on return, as around pal_hlt(). MWAIT with
// ECX bit 0 ends for a pending interrupt although they are off: none can slip in between the decision and the rest.
#include "deep_idle.h"
unsigned int blade_idle_level;          // debug.blade_idle (rootprobe/idle_sysctl.c)
unsigned int blade_idle_can;            // MWAIT, its extensions, and a local timer that runs on in deep rest: looked up at the first use

static void
blade_rest(uint64_t now, uint64_t deadline)
{
	static uint64_t place[MAX_CPUS][8] __attribute__((aligned(64)));
	const unsigned level = blade_rest_for(blade_idle_level, deadline > now ? deadline - now : 0);

	if (level && !blade_idle_can) {
		uint32_t r1[4], r5[4], r6[4];
		do_cpuid(1, r1);
		do_cpuid(5, r5);
		do_cpuid(6, r6);
		blade_idle_can = (r1[ecx] >> 3 & 1) && (r5[ecx] & 3) == 3 && (r6[eax] >> 2 & 1) ? 1 : 2;
	}
	if (!level || blade_idle_can != 1) {
		pal_hlt();
		pal_cli();
		return;
	}
	__asm__ volatile ("monitor" :: "a" (&place[cpu_number()][0]), "c" (0), "d" (0));
	__asm__ volatile ("mwait" :: "a" (blade_rests[level].hint), "c" (1) : "memory");
	__asm__ volatile ("sti; nop; cli" ::: "memory");        // now the interrupt that ended it
}

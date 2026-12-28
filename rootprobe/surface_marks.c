// Surface bring-up only: the kernel's early steps written on the screen, before its own console exists.
// kernel_debug_string_early() (renamed to blade_kdse_orig in a copy of kdebug.o) and panic() (renamed to
// blade_panic_orig in a copy of debug.o) are wrapped here. The firmware framebuffer is mapped through one PML4 slot
// of XNU's IdlePML4 (492, unused: KASAN is 494-495, the double map 493, the physmap 496 and up), with 2 MiB pages,
// uncached. Nothing is drawn unless CR3 holds IdlePML4 and the slot is free or already ours.
#include <stdint.h>
#include <stdarg.h>
#include <pexpert/pexpert.h>
#include <pexpert/i386/boot.h>
#include "surface_font.h"

extern uint64_t *IdlePML4;
extern void blade_kdse_orig(const char *message);
extern void panic_trap_to_debugger(const char *format, va_list *args, unsigned int reason, void *ctx,
    uint64_t options, void *data, unsigned long caller, const char *initiator);

#define HIGH 0xffffff8000000000ULL
#define SLOT 492ULL
#define NX (1ULL << 63)
#define SCALE 2
#define LINE (16 * SCALE + 2)
#define COLUMN (50 * 8 * SCALE)
#define TOP 40

static volatile uint64_t blade_tables[3 * 512] __attribute__((aligned(4096)));   // PDPT, screen PD, GPU registers PD
static unsigned blade_line;
static unsigned blade_refused;   // why blade_screen last said no (shown on the next line that draws)
static boot_args *blade_args;     // from PE_init_platform's argument, before PE_state is filled in

static int blade_quiet;           // the loader showed the logo (efi/quiet.h): no text, except for a crash

/* First thing in vstart (tools/root_mount.py), while memory is still at its physical addresses. */
void blade_early_args(const boot_args *args);
void
blade_early_args(const boot_args *args)
{
	blade_quiet = args->Video.v_display == GRAPHICS_MODE;
}

static volatile uint32_t *blade_gpu;

static uint32_t
blade_pci_read(unsigned device, unsigned reg)
{
	uint32_t address = 0x80000000u | device << 11 | reg, value;
	__asm__ volatile ("outl %0, %1" : : "a"(address), "Nd"((uint16_t)0xcf8));
	__asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"((uint16_t)0xcfc));
	return value;
}

static uint64_t
blade_gpu_bar(void)
{
	if (blade_pci_read(2, 0) != 0x9a498086u) {           // Surface Iris Xe only
		return 0;
	}
	uint32_t lo = blade_pci_read(2, 0x10), hi = blade_pci_read(2, 0x14);
	uint64_t bar = ((uint64_t)hi << 32 | lo) & ~0xfULL;
	return (lo & 6) == 4 && bar && !(bar & ((16ULL << 20) - 1)) && bar < (1ULL << 46) ? bar : 0;
}

static volatile uint32_t *
blade_screen(unsigned *stride, unsigned *width, unsigned *height)
{
	boot_args *a = PE_state.bootArgs ? (boot_args *)PE_state.bootArgs : blade_args;
	// Before PE_init_platform: the Surface's firmware screen as its check program read it (GOP 2400x1600, BGR, stride 2400).
	static boot_args fallback;
	if (!a) {
		fallback.Video.v_baseAddr = 0x4000000000ULL;
		fallback.Video.v_rowBytes = 2400 * 4;
		fallback.Video.v_width = 2400;
		fallback.Video.v_height = 1600;
		fallback.Video.v_depth = 32;
		a = &fallback;
	}
	if ( a->Video.v_depth != 32 || !a->Video.v_baseAddr || a->Video.v_rowBytes < 4096 ||
	    a->Video.v_width < 1024 || a->Video.v_height < 600) {
		blade_refused = 2;
		return 0;
	}
	uint64_t cr3;
	__asm__ volatile ("mov %%cr3,%0" : "=r"(cr3));
	// The active root: XNU's IdlePML4, or before it BootPML4 in __HIB; XNU's boot tables map the low 4 GiB at HIGH.
	uint64_t top = cr3 & 0x000ffffffffff000ULL;
	if (!(IdlePML4 && top == (uint64_t)IdlePML4 - HIGH) && !(top >= 0x100000 && top < (1ULL << 32))) {
		blade_refused = 3;
		return 0;
	}
	volatile uint64_t *root = (volatile uint64_t *)(top | HIGH);
	uint64_t pa = (uint64_t)blade_tables - HIGH;
	uint64_t mine = NX | pa | 3;
	uint64_t fb = a->Video.v_baseAddr, base = fb & ~((2ULL << 20) - 1);
	if ((root[SLOT] & ~0x60ULL) != mine) {     // the CPU sets Accessed (0x20) and Dirty (0x40) in the entry once used
		uint64_t span = (uint64_t)a->Video.v_rowBytes * a->Video.v_height;
		uint64_t count = (fb - base + span + (2ULL << 20) - 1) >> 21;
		if (root[SLOT] || count > 512 || fb > (1ULL << 46)) {
			blade_refused = root[SLOT] ? 4 : 5;
			return 0;
		}
		for (uint64_t i = 0; i < count; i++) {
			blade_tables[512 + i] = NX | (base + (i << 21)) | 0x83;   // present, write, 2 MiB, write-back: wbinvd after each line
		}
		blade_tables[0] = NX | (pa + 4096) | 3;
		// The integrated GPU's registers (00:02.0 BAR0, 16 MiB), read-only use: panel self refresh and DC state.
		uint64_t bar = blade_gpu_bar();
		if (bar) {
			for (uint64_t i = 0; i < 8; i++) {
				blade_tables[1024 + i] = NX | (bar + (i << 21)) | 0x9b;   // uncached 2 MiB
			}
			blade_tables[1] = NX | (pa + 8192) | 3;
			blade_gpu = (volatile uint32_t *)(0xffff000000000000ULL | (SLOT << 39) | (1ULL << 30));
		}
		__asm__ volatile ("mfence" ::: "memory");
		root[SLOT] = mine;
		__asm__ volatile ("mov %%cr3,%%rax; mov %%rax,%%cr3" ::: "rax", "memory");
	}
	*stride = a->Video.v_rowBytes / 4;
	*width = a->Video.v_width;
	*height = a->Video.v_height;
	return (volatile uint32_t *)(0xffff000000000000ULL | (SLOT << 39) | (fb - base));
}

static void
blade_write(const char *text, uint32_t colour)
{
	if (blade_quiet) {
		return;
	}
	unsigned stride, width, height;
	volatile uint32_t *s = blade_screen(&stride, &width, &height);
	if (!s) {
		blade_line++;
		return;
	}
	// A small square per call at the right end of the top bar, drawn first: shows the call was reached.
	static unsigned calls;
	unsigned sx = width - 14 * (++calls % 160) - 14;
	for (unsigned y = 4; y < 14; y++) {
		for (unsigned x = 0; x < 10; x++) {
			s[y * stride + sx + x] = colour;
		}
	}
	__asm__ volatile ("wbinvd" ::: "memory");
	unsigned rows = (height - TOP) / LINE, columns = width / COLUMN;
	unsigned at = blade_line++ % (rows * columns);
	unsigned x0 = (at / rows) * COLUMN + 8, y0 = TOP + (at % rows) * LINE;
	char line[80];
	unsigned n = 0, number = blade_line;
	char digits[6];
	unsigned d = 0;
	do {
		digits[d++] = (char)('0' + number % 10);
		number /= 10;
	} while (number && d < sizeof(digits));
	while (d) {
		line[n++] = digits[--d];
	}
	line[n++] = ' ';
	if (blade_refused) {        // a refused line came before this one
		line[n++] = '[';
		line[n++] = (char)('0' + blade_refused);
		line[n++] = ']';
		line[n++] = ' ';
		blade_refused = 0;
	}
	for (unsigned i = 0; text && text[i] && n < 48; i++) {
		line[n++] = text[i];
	}
	uint32_t lo, hi;
	__asm__ volatile ("lfence; rdtsc" : "=a"(lo), "=d"(hi));
	uint64_t start = (uint64_t)hi << 32 | lo;
	for (unsigned y = 0; y < LINE; y++) {
		for (unsigned x = 0; x < COLUMN - 8 && x0 + x < width; x++) {
			s[(y0 + y) * stride + x0 + x] = 0;
		}
	}
	__asm__ volatile ("lfence; rdtsc" : "=a"(lo), "=d"(hi));
	// Time of the ~27,000 background writes, in ms at the Surface's 3302.4 MHz TSC (38.4 MHz x 172 / 2).
	uint64_t ms = (((uint64_t)hi << 32 | lo) - start) / 3302400;
	const char *tag = " clear ms ";
	for (unsigned i = 0; tag[i]; i++) {
		line[n++] = tag[i];
	}
	char msd[12];
	unsigned m = 0;
	do {
		msd[m++] = (char)('0' + ms % 10);
		ms /= 10;
	} while (ms && m < sizeof(msd));
	while (m) {
		line[n++] = msd[--m];
	}
	static int shown;
	if (!shown && n < 40) {     // first line only: SRD_CTL A, PSR2_CTL A, DC_STATE_EN (bit 31 = PSR on)
		shown = 1;
		uint32_t v[3] = {0xffffffffu, 0xffffffffu, 0xffffffffu};
		if (blade_gpu) {
			v[0] = blade_gpu[0x60800 / 4];
			v[1] = blade_gpu[0x60900 / 4];
			v[2] = blade_gpu[0x45504 / 4];
		}
		for (unsigned k = 0; k < 3; k++) {
			line[n++] = ' ';
			for (int shift = 28; shift >= 0; shift -= 4) {
				line[n++] = "0123456789abcdef"[(v[k] >> shift) & 15];
			}
		}
	}
	for (unsigned c = 0; c < n; c++) {
		unsigned char ch = (unsigned char)line[c];
		const unsigned char *glyph = blade_font[(ch < 32 || ch > 126) ? 0 : ch - 32];
		for (unsigned r = 0; r < 16 * SCALE; r++) {
			unsigned char bits = glyph[r / SCALE];
			for (unsigned k = 0; k < 8 * SCALE; k++) {
				if (bits & (0x80 >> (k / SCALE))) {
					unsigned x = x0 + c * 8 * SCALE + k;
					if (x < width) {
						s[(y0 + r) * stride + x] = colour;
					}
				}
			}
		}
	}
	__asm__ volatile ("wbinvd" ::: "memory");      // the window is write-back: push the line out to the screen
}

void blade_mark(const char *message);
void
blade_mark(const char *message)
{
	blade_write(message, 0x0080c0ff);
	blade_write("  (again)", 0x0080c0ff);   // a second draw right after: tells a drawing fault from a stop
}

void
kernel_debug_string_early(const char *message)
{
	blade_write(message, 0x00ffffff);
	blade_kdse_orig(message);
}

extern int vsnprintf(char *, __SIZE_TYPE__, const char *, va_list);

/* The panic message with its real values, in pieces that fit one column: it breaks at line ends and after commas. */
static void
blade_panic_text(const char *text)
{
	while (*text) {
		char piece[49];
		unsigned n = 0, comma = 0;
		while (text[n] && text[n] != '\n' && n < 48) {
			piece[n] = text[n];
			n++;
			if (piece[n - 1] == ',') {
				comma = n;
			}
		}
		if (n == 48 && text[n] && text[n] != '\n' && text[n] != ',' && comma) {
			n = comma;
		}
		piece[n] = 0;
		if (n) {
			blade_write(piece, 0x00ff8080);
		}
		text += n;
		while (*text == '\n' || *text == ' ' || (n == 48 && *text == ',')) {
			text++;
		}
	}
}

#undef panic
void
panic(const char *str, ...)
{
	static int panicking;
	const int again_in = panicking++;
	blade_quiet = 0;            // a crash is shown even after the logo. It restarted at first: a crash in every start became a loop without a word (2026-12-23)
	if (again_in) {             // a panic inside the panic screen: name it once, then stop here instead of looping
		if (again_in == 1 && blade_line < 200) {
			static char inner[600];
			va_list values;
			blade_write("AND THE CRASH SCREEN CRASHED:", 0x00ffff40);
			blade_write(str, 0x00ffff40);
			va_start(values, str);
			vsnprintf(inner, sizeof(inner), str, values);
			va_end(values);
			blade_panic_text(inner);
		}
		for (;;) {
			__asm__ volatile ("cli; hlt");
		}
	}
	// A crash inside a program's call has that program's page tables, and blade_screen() refuses those: the screen went black without a word
	// (2026-12-23, the NVIDIA driver). The kernel's own half is the same in both, so the kernel's own tables do. The firmware's picture first.
	// Painting takes long and nobody answers meanwhile: another processor lost its patience after a quarter of a second and stopped this one before the
	// message was written (28 Dec 2026). With this set none of them waits by the clock any more (machine_timeout_suspended).
	extern volatile boolean_t pmap_tlb_flush_timeout;
	pmap_tlb_flush_timeout = TRUE;
	extern void blade_screen_home(void);
	extern int blade_late;                  // darwin27/boot_log.inc: the login is near, the kernel's own tables are long complete
	uint64_t cr3_before;
	__asm__ volatile ("cli; mov %%cr3,%0" : "=r"(cr3_before));
	if (blade_late && IdlePML4) {
		blade_screen_home();
		__asm__ volatile ("mov %0,%%cr3" :: "r"((uint64_t)IdlePML4 - HIGH) : "memory");
	}
	unsigned stride, width, height;
	volatile uint32_t *s = blade_screen(&stride, &width, &height);
	if (s) {
		for (unsigned y = 0; y < height; y++) {         // the old text goes too: it made the message unreadable
			for (unsigned x = 0; x < width; x++) {
				s[y * stride + x] = y < 24 ? 0x00e00000 : 0;
			}
		}
		__asm__ volatile ("wbinvd" ::: "memory");
		blade_line = 0;
	}
	blade_write("PANIC:", 0x00ff4040);
	blade_write(str, 0x00ff4040);
	{
		static char text[1200];
		va_list values;
		va_start(values, str);
		vsnprintf(text, sizeof(text), str, values);
		va_end(values);
		blade_panic_text(text);
		// Who called whom, from the saved frame pointers; the kernel is never moved, so these addresses can be looked up.
		uint64_t *frame = __builtin_frame_address(0);
		for (unsigned i = 0; i < 16 && (uint64_t)frame >= HIGH && !((uint64_t)frame & 7); i++) {
			uint64_t *next = (uint64_t *)frame[0], back = frame[1];
			char line[24] = "from ";
			for (unsigned k = 0; k < 16; k++) {
				line[5 + k] = "0123456789abcdef"[(back >> (60 - 4 * k)) & 15];
			}
			blade_write(line, 0x00ffff80);
			if (next <= frame) {
				break;
			}
			frame = next;
		}
	}
	{   // Raw processor answers and the kernel's own record of them, for the CPU checks.
		uint32_t r[13];
		uint32_t a, b, c, d;
		__asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0), "c"(0));
		r[0] = a;
		__asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
		r[1] = a;
		__asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0x15), "c"(0));
		r[2] = a; r[3] = b; r[4] = c;
		uint32_t lo, hi;
		__asm__ volatile ("rdmsr" : "=a"(lo), "=d"(hi) : "c"(0x1a0));
		r[5] = hi; r[6] = lo;
		// Vendor string (leaf 0 ebx/edx/ecx) and leaf 0x16 (base/max/bus MHz). Not cpuid_info(): on first use it reruns the check.
		__asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0), "c"(0));
		r[7] = b; r[8] = d; r[9] = c;
		__asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0x16), "c"(0));
		r[10] = a; r[11] = b; r[12] = c;
		static const char *names[5] = {"cpu max/sig ", "leaf15 a/b/c ", "msr1a0 ", "vendor ", "leaf16 "};
		static const unsigned from[5] = {0, 2, 5, 7, 10}, to[5] = {2, 5, 7, 10, 13};
		for (unsigned t = 0; t < 5; t++) {
			char text[48];
			unsigned n = 0;
			for (const char *q = names[t]; *q; q++) {
				text[n++] = *q;
			}
			for (unsigned i = from[t]; i < to[t]; i++) {
				unsigned digits = 8;
				while (digits > 1 && !((r[i] >> (4 * (digits - 1))) & 15)) {
					digits--;
				}
				while (digits) {
					text[n++] = "0123456789abcdef"[(r[i] >> (4 * --digits)) & 15];
				}
				text[n++] = ' ';
			}
			text[n] = 0;
			blade_write(text, 0x00ffc0c0);
		}
	}
	if (blade_late && IdlePML4 && s) {
		// The desktop was up: the other processors may still show their own picture, and Apple's part cleared ours. So stay here and keep the text up.
		static char again[1200];
		va_list values;
		va_start(values, str);
		vsnprintf(again, sizeof(again), str, values);
		va_end(values);
		for (;;) {
			for (unsigned k = 0; k < 3000; k++) {
				uint32_t lo, hi;
				__asm__ volatile ("lfence; rdtsc" : "=a"(lo), "=d"(hi));
				const uint64_t until = ((uint64_t)hi << 32 | lo) + 3302400;
				do {
					__asm__ volatile ("pause; rdtsc" : "=a"(lo), "=d"(hi));
				} while (((uint64_t)hi << 32 | lo) < until);
				blade_screen_home();
			}
			const unsigned line = blade_line;
			blade_line = 0;
			blade_write("PANIC (stays here; hold the power button):", 0x00ff4040);
			blade_panic_text(again);
			blade_line = line;
		}
	}
	(void)cr3_before;
	va_list args;
	va_start(args, str);
	panic_trap_to_debugger(str, &args, 0, 0, 0, 0, (unsigned long)(char *)__builtin_return_address(0), 0);
	va_end(args);
	for (;;) {
		__asm__ volatile ("cli; hlt");
	}
}

/* Steps before the kernel's first kernel_debug_string_early: each original is renamed blade_<name>_orig. */
#define BLADE_WRAP(type, name, ret, call, ...) \
	extern type blade_##name##_orig(__VA_ARGS__); \
	type name(__VA_ARGS__) { blade_write(#name, 0x00ffff60); ret blade_##name##_orig call; }
#define BLADE_WRAP_VOID(name, call, ...) \
	extern void blade_##name##_orig(__VA_ARGS__); \
	void name(__VA_ARGS__) { blade_write(#name, 0x00ffff60); blade_##name##_orig call; blade_write(#name " done", 0x0080ff80); }

void
PE_init_platform(boolean_t vm_initialized, void *args)
{
	extern void blade_PE_init_platform_orig(boolean_t, void *);
	if (!vm_initialized && args) {
		blade_args = (boot_args *)args;
	}
	blade_write(vm_initialized ? "PE_init_platform(TRUE)" : "PE_init_platform(FALSE)", 0x00ffff60);
	blade_PE_init_platform_orig(vm_initialized, args);
	blade_write("PE_init_platform done", 0x0080ff80);
}
/* The kernel probes fixed UART addresses (0xFE036000, 0xFE034000, then 0xFE410000) before it can read boot-args. On the
 * Surface the boot stopped inside serial_init (21 December, photo: last line "1 serial_init"). There is no serial
 * console here: report none, so lpss/legacy/pcie UART output stays off (every user checks the *_enabled flags). */
int
serial_init(void)
{
	blade_write("serial_init skipped (no serial port)", 0x0080ff80);
	return 0;
}
BLADE_WRAP_VOID(pal_i386_init, ())
BLADE_WRAP_VOID(tsc_init, ())
BLADE_WRAP_VOID(rtclock_early_init, ())
BLADE_WRAP(int, cpu_data_alloc, return, (boot_cpu), int boot_cpu)
BLADE_WRAP_VOID(cpu_desc_init, (cdp), void *cdp)
BLADE_WRAP_VOID(cpu_desc_load, (cdp), void *cdp)
BLADE_WRAP_VOID(cpu_syscall_init, (cdp), void *cdp)

/* Early exceptions (before XNU's own IDT): XNU's vstart_trap_handler is a bare hlt (renamed blade_vstart_trap_orig).
 * This one saves RAX, RCX, RDX, paints a red bar and writes the registers, the top of the trap frame, CR2 and the
 * bytes at the faulting instruction (0F 30 = wrmsr, 0F 32 = rdmsr: RCX then names the MSR). Then it halts. */
__asm__ (
	"	.text\n"
	"	.globl _vstart_trap_handler\n"
	"_vstart_trap_handler:\n"
	"	push %rax\n"
	"	push %rcx\n"
	"	push %rdx\n"
	"	mov %rsp, %rdi\n"
	"	and $-16, %rsp\n"
	"	call _blade_early_trap\n"
	"1:	cli\n"
	"	hlt\n"
	"	jmp 1b\n");

static void
blade_hex(char *out, const char *label, uint64_t value)
{
	unsigned n = 0;
	while (*label) {
		out[n++] = *label++;
	}
	out[n++] = '0';
	out[n++] = 'x';
	for (int shift = 60; shift >= 0; shift -= 4) {
		out[n++] = "0123456789abcdef"[(value >> shift) & 15];
	}
	out[n] = 0;
}

static int
blade_text_address(uint64_t at)
{
	return at >= 0xffffff8000100000ULL && at < 0xffffff8004000000ULL;
}

void blade_early_trap(uint64_t *saved);
void
blade_early_trap(uint64_t *saved)
{
	unsigned stride, width, height;
	volatile uint32_t *s = blade_screen(&stride, &width, &height);
	if (s) {
		for (unsigned y = 0; y < 24; y++) {
			for (unsigned x = 0; x < width; x++) {
				s[y * stride + x] = 0x00e00000;
			}
		}
		__asm__ volatile ("wbinvd" ::: "memory");
	}
	char line[48];
	uint64_t cr2;
	__asm__ volatile ("mov %%cr2,%0" : "=r"(cr2));
	blade_write("EARLY CPU TRAP", 0x00ff4040);
	blade_hex(line, "rax ", saved[2]); blade_write(line, 0x00ff4040);
	blade_hex(line, "rcx ", saved[1]); blade_write(line, 0x00ff4040);
	blade_hex(line, "rdx ", saved[0]); blade_write(line, 0x00ff4040);
	for (unsigned i = 0; i < 4; i++) {
		char label[8] = {'s', 't', 'k', (char)('0' + i), ' ', 0};
		blade_hex(line, label, saved[3 + i]);
		blade_write(line, 0x00ff4040);
	}
	blade_hex(line, "cr2 ", cr2); blade_write(line, 0x00ff4040);
	for (unsigned i = 0; i < 2; i++) {        // stk0 is RIP without an error code, stk1 with one
		uint64_t rip = saved[3 + i];
		if (blade_text_address(rip)) {
			uint64_t bytes = 0;
			for (unsigned b = 0; b < 8; b++) {
				bytes = bytes << 8 | *(volatile uint8_t *)(rip + b);
			}
			blade_hex(line, i ? "code@stk1 " : "code@stk0 ", bytes);
			blade_write(line, 0x00ff4040);
		}
	}
}

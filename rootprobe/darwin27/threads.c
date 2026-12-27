/*
 * VM diagnosis (boot-arg blade-threads=SECONDS): where every thread of every program waits, that long into the boot.
 * After the owner's xnulinux patch 0018. Frames are the program's own addresses: use -disable_aslr to name them.
 */
#include <kern/thread.h>
#include <kern/thread_call.h>
#include <kern/task.h>
#include <kern/clock.h>
#include <kern/startup.h>
#include <i386/proc_reg.h>
#include <i386/pmap.h>
#include <machine/machine_routines.h>
#include <vm/vm_map_xnu.h>
#include <pexpert/pexpert.h>
#include <i386/pio.h>

#include "say.h"

extern lck_mtx_t tasks_threads_lock;
extern queue_head_t threads;
extern queue_head_t tasks;
extern char *proc_name_address(void *p);
extern int proc_ppid(struct proc *);

extern int vsnprintf(char *, size_t, const char *, va_list);

static volatile uint32_t busy;
#ifndef BLADE_VM_DISK
/* The laptop: kept here until boot_log.inc writes it to the disk. What does not fit is dropped. */
static char kept[1024 * 1024];
static uint32_t kept_in, kept_out;
/* Only what explains a failure: traces, programs' own messages, crashes, and ends other than status 0 or the shutdown's kills. */
static char notable[16 * 1024];
static uint32_t notable_in;

static const char *
blade_find(const char *text, const char *word)
{
	size_t length = strlen(word);
	for (; *text; text++) {
		if (!strncmp(text, word, length)) {
			return text;
		}
	}
	return NULL;
}

static bool
blade_notable(const char *line)
{
	if (!strncmp(line, "blade-trace ", 12) || !strncmp(line, "blade-log ", 10) || !strncmp(line, "blade-crash ", 12) ||
	    !strncmp(line, "blade-why ", 10) || !strncmp(line, "blade-crash-frames ", 19) || !strncmp(line, "blade-deny ", 11)) {
		return true;
	}
	if (strncmp(line, "blade-exit ", 11)) {
		return false;
	}
	const char *status = blade_find(line, " status ");
	const char *signal = blade_find(line, " signal ");
	if (!status || !signal) {
		return true;
	}
	bool clean = status[8] == '0' && status[9] == ' ';
	bool killed = !strncmp(signal + 8, "9 ", 2) || !strncmp(signal + 8, "15 ", 3);
	bool quiet = signal[8] == '0' && signal[9] == ' ';
	return !killed && !(clean && quiet);
}

size_t
blade_log_take(char *part, size_t size)
{
	size_t n = 0;
	boolean_t enabled = ml_set_interrupts_enabled(FALSE);
	while (__sync_lock_test_and_set(&busy, 1)) {
		__builtin_ia32_pause();
	}
	while (n < size && kept_out != kept_in) {
		part[n++] = kept[kept_out++ % sizeof(kept)];
	}
	__sync_lock_release(&busy);
	ml_set_interrupts_enabled(enabled);
	return n;
}

/* The last notable lines (see blade_notable), without taking them (for the screen at shutdown when nothing could write the log). */
size_t
blade_log_tail(char *part, size_t size)
{
	size_t n = 0;
	boolean_t enabled = ml_set_interrupts_enabled(FALSE);
	while (__sync_lock_test_and_set(&busy, 1)) {
		__builtin_ia32_pause();
	}
	uint32_t from = notable_in > size ? notable_in - (uint32_t)size : 0;
	if (notable_in - from > sizeof(notable)) {
		from = notable_in - (uint32_t)sizeof(notable);
	}
	while (from != notable_in) {
		part[n++] = notable[from++ % sizeof(notable)];
	}
	__sync_lock_release(&busy);
	ml_set_interrupts_enabled(enabled);
	return n;
}
#endif

void
blade_say(const char *format, ...)
{
	char line[640];
	va_list list;
	boolean_t enabled;

	va_start(list, format);
	vsnprintf(line, sizeof(line), format, list);
	va_end(list);
	enabled = ml_set_interrupts_enabled(FALSE);
	while (__sync_lock_test_and_set(&busy, 1)) {
		__builtin_ia32_pause();
	}
#ifdef BLADE_VM_DISK
	for (const char *c = line; *c; c++) {
		outb(0xe9, *c);
	}
#else
	for (const char *c = line; *c && kept_in - kept_out < sizeof(kept); c++) {
		kept[kept_in++ % sizeof(kept)] = *c;
	}
	if (blade_notable(line)) {
		for (const char *c = line; *c; c++) {
			notable[notable_in++ % sizeof(notable)] = *c;
		}
	}
#endif
	__sync_lock_release(&busy);
	ml_set_interrupts_enabled(enabled);
#ifndef BLADE_VM_DISK
	/* Boot-arg blade-console=1: also on the screen, for a system with no writable disk for the log (Apple's Recovery). */
	static int console = -1;
	if (console < 0) {
		int value = 0;
		console = PE_parse_boot_argn("blade-console", &value, sizeof(value)) && value;
	}
	if (console) {
		printf("%s", line);
	}
#endif
}

/*
 * Driver-matching threads that wait inside a driver. An idle one waits for work only a few calls deep. The frames are
 * kernel addresses; the collection is not slid, so private/vm/scripts/ksym.py can name them.
 */
unsigned
blade_stuck_drivers(boolean_t print)
{
	thread_t thread;
	unsigned found = 0;

	lck_mtx_lock(&tasks_threads_lock);
	queue_iterate(&threads, thread, thread_t, threads) {
		char name[MAXTHREADNAMESIZE] = "", chain[400] = "";
		vm_offset_t stack = thread->kernel_stack, at;
		size_t used = 0;
		int depth = 0;

		if (get_threadtask(thread) != kernel_task || stack == 0 || thread == current_thread() ||
		    (thread->state & (TH_RUN | TH_WAIT)) != TH_WAIT) {
			continue;
		}
		thread_get_thread_name(thread, name);
		if (strncmp(name, "IOConfigThread", 14) != 0) {
			continue;
		}
		at = STACK_IKS(stack)->k_rbp;
		while (depth < 24 && (at & 7) == 0 && at >= stack && at < stack + kernel_stack_size - 16) {
			const uint64_t *frame = (const uint64_t *)at;
			if (depth < 20) {
				used += scnprintf(chain + used, sizeof(chain) - used, " %llx", frame[1] & 0xffffffffULL);
			}
			depth++;
			if (frame[0] <= at) {
				break;
			}
			at = frame[0];
		}
		if (depth > 7) {
			found++;
			if (print) {
				printf("waiting driver, %s:%s\n", name, chain);
			}
		}
	}
	lck_mtx_unlock(&tasks_threads_lock);
	return found;
}

/* Where one kernel thread waits, as return addresses. */
void blade_thread_chain(thread_t thread, char *chain, size_t size);
void
blade_thread_chain(thread_t thread, char *chain, size_t size)
{
	vm_offset_t stack = thread->kernel_stack, at;
	size_t used = 0;

	if (stack == 0 || (thread->state & (TH_RUN | TH_WAIT)) != TH_WAIT) {
		scnprintf(chain, size, " (running)");
		return;
	}
	at = STACK_IKS(stack)->k_rbp;
	for (int i = 0; i < 18 && (at & 7) == 0 && at >= stack && at < stack + kernel_stack_size - 16; i++) {
		const uint64_t *frame = (const uint64_t *)at;
		used += scnprintf(chain + used, size - used, " %llx", frame[1] & 0xffffffffULL);
		if (frame[0] <= at) {
			break;
		}
		at = frame[0];
	}
}

static thread_call_t blade_threads_call;

/* Read a program's memory only where it is already present: a page-in here would wait with the lock held. */
static bool
peek(task_t task, uint64_t at, uint64_t *out, size_t size)
{
	for (size_t i = 0; i < size / sizeof(*out); i++, at += sizeof(*out)) {
		ppnum_t page = pmap_find_phys(get_task_pmap(task), at);
		if (page == 0) {
			return false;
		}
		out[i] = ml_phys_read_double_64(((uint64_t)page << PAGE_SHIFT) | (at & PAGE_MASK));
	}
	return true;
}

#ifndef BLADE_VM_DISK
/* The laptop's log keeps only the programs the login needs. */
static bool
blade_login_program(const char *name)
{
	static const char *const names[] = {"loginwindow", "SecurityAgent", "authd", "authorizationhos", "opendirectoryd", "AppSSO",
		                            "coreauthd", "WindowServer", "securityd", "ctkd", "UserAccountUpda", "Dock", "Finder"};
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		if (strncmp(name, names[i], strlen(names[i])) == 0) {
			return true;
		}
	}
	return false;
}
#endif

static void
blade_threads_print(__unused thread_call_param_t a, __unused thread_call_param_t b)
{
	thread_t thread;
	task_t task_each;
	char stack_of[MAXTHREADNAMESIZE] = "";

	PE_parse_boot_argn("blade-stack", stack_of, sizeof(stack_of));
	lck_mtx_lock(&tasks_threads_lock);
	blade_say("blade-thread begin\n");
	queue_iterate(&tasks, task_each, task_t, tasks) {
		void *p = task_each != kernel_task ? get_bsdtask_info(task_each) : NULL;
		if (p != NULL) {
			blade_say("blade-ps %s[%d] parent %d threads %d suspended %d\n", proc_name_address(p), proc_pid(p), proc_ppid(p),
			    task_each->thread_count, task_each->suspend_count);
		}
	}
	queue_iterate(&threads, thread, thread_t, threads) {
		task_t task = get_threadtask(thread);
		void *p = task != NULL && task != kernel_task ? get_bsdtask_info(task) : NULL;
		x86_saved_state64_t *state;
		uint64_t at, frame[2];

#ifndef BLADE_VM_DISK
		if (p != NULL && !blade_login_program(proc_name_address(p))) {
			continue;
		}
#endif
		if (p != NULL && (thread->machine.iss == NULL || !thread_is_64bit_addr(thread))) {
			blade_say("blade-args %s[%d] %llu parent %d: no user state\n", proc_name_address(p), proc_pid(p),
			    thread->thread_id, proc_ppid(p));
		}
		if (p == NULL || thread->machine.iss == NULL || !thread_is_64bit_addr(thread)) {
			continue;
		}
		state = USER_REGS64(thread);
		char chain[400] = "";
		size_t used = 0;
		at = state->rbp;
		for (int i = 0; i < 18 && at != 0 && (at & 7) == 0 && at < VM_MAX_USER_PAGE_ADDRESS; i++) {
			if (!peek(task, at, frame, sizeof(frame)) || frame[1] == 0) {
				break;
			}
			used += scnprintf(chain + used, sizeof(chain) - used, " %#llx", frame[1]);
			if (frame[0] <= at) {
				break;
			}
			at = frame[0];
		}
		blade_say("blade-thread %s[%d] %llu state %#x %#llx%s\n", proc_name_address(p), proc_pid(p), thread->thread_id,
		    thread->state, state->isf.rip, chain);
		blade_say("blade-args %s[%d] %llu parent %d: %#llx %#llx %#llx %#llx %#llx %#llx\n", proc_name_address(p), proc_pid(p),
		    thread->thread_id, proc_ppid(p), state->rdi, state->rsi, state->rdx, state->r10, state->r8, state->r9);
		if (strcmp(proc_name_address(p), stack_of) == 0) {
			/* A translated program keeps its own (ARM) return addresses in data, not in frames. */
			uint64_t words[4];
			for (at = state->isf.rsp & ~31ULL; at < (state->isf.rsp & ~31ULL) + 0x6000; at += sizeof(words)) {
				if (!peek(task, at, words, sizeof(words))) {
					break;
				}
				blade_say("blade-stack %#llx %#llx %#llx %#llx %#llx\n", at, words[0], words[1], words[2], words[3]);
			}
		}
	}
	blade_say("blade-report finished\n");
	lck_mtx_unlock(&tasks_threads_lock);
#ifndef BLADE_VM_DISK
	static unsigned reports;
	if (++reports < 8) {    /* again each minute: one moment does not tell slow from stuck */
		uint64_t deadline;
		clock_interval_to_deadline(60, NSEC_PER_SEC, &deadline);
		thread_call_enter_delayed(blade_threads_call, deadline);
	}
#endif
}

__startup_func
static void
blade_threads_init(void)
{
	uint32_t seconds = 0;
	uint64_t deadline;

	if (!PE_parse_boot_argn("blade-threads", &seconds, sizeof(seconds)) || seconds == 0) {
		return;
	}
	blade_threads_call = thread_call_allocate_with_options(blade_threads_print, NULL, THREAD_CALL_PRIORITY_HIGH,
#ifdef BLADE_VM_DISK
	    THREAD_CALL_OPTIONS_ONCE);
#else
	    0);
#endif
	clock_interval_to_deadline(seconds, NSEC_PER_SEC, &deadline);
	thread_call_enter_delayed(blade_threads_call, deadline);
}
STARTUP(THREAD_CALL, STARTUP_RANK_LAST, blade_threads_init);

#ifndef BLADE_VM_DISK
#include "watch.inc"
#endif

/* For speed_auto.h: how many other processors work for a program just now that is neither background nor utility work. A glance
 * without a lock. By the class, which follows the base priority: current_pri falls from 31 to 5 when all processors are busy (measured 27 Dec). */
#include <kern/processor.h>
unsigned int blade_busy_processors(void);
unsigned int
blade_busy_processors(void)
{
	unsigned int busy = 0;
	const int here = cpu_number();

	for (int i = 0; i < MAX_CPUS; i++) {
		const processor_t p = processor_array[i];
		if (p == PROCESSOR_NULL || i == here || p->state != PROCESSOR_RUNNING) {
			continue;
		}
		switch (p->current_perfctl_class) {
		case PERFCONTROL_CLASS_REALTIME:
		case PERFCONTROL_CLASS_NONUI:
		case PERFCONTROL_CLASS_USER_INITIATED:
		case PERFCONTROL_CLASS_UI:
		case PERFCONTROL_CLASS_ABOVEUI:
			busy++;
			break;
		default:
			break;
		}
	}
	return busy;
}

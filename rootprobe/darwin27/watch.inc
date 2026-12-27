/*
 * Where does WindowServer's time go? boot-arg blade-watch=1. While the desktop changes, for one second in four, every 2 ms:
 * where each processor that runs WindowServer is, and where its threads wait that ran in the last 30 ms. Program addresses.
 * Included in threads.c.
 */
#include <i386/mp.h>
#include <i386/cpu_data.h>
#include <kern/sched_prim.h>

enum { WATCH_DEPTH = 22, WATCH_WINDOWS = 24, WATCH_CPUS = 16 };
struct blade_seen { uint64_t thread, kernel, frame[WATCH_DEPTH]; uint32_t depth; };
static struct blade_seen blade_seen_now[WATCH_CPUS];
static task_t blade_watched;
static volatile uint64_t blade_frame_last;

/* The display pipe shows a picture. */
void blade_frame_shown(void);
void
blade_frame_shown(void)
{
	blade_frame_last = mach_absolute_time();
}

/* Without any lock: the interrupted code may hold the pmap's. Only where real memory is. */
static bool
blade_peek(pmap_t pmap, uint64_t at, uint64_t *out)
{
	uint64_t table = pmap->pm_cr3 & 0x000ffffffffff000ULL;

	for (int shift = 39;; shift -= 9) {
		if (table == 0 || !pmap_valid_page((ppnum_t)(table >> 12))) {
			return false;
		}
		const uint64_t entry = ml_phys_read_double_64(table + (at >> shift & 511) * 8);
		if (!(entry & 1)) {
			return false;
		}
		if (shift == 12 || (entry & 0x80)) {
			const uint64_t mask = (1ULL << shift) - 1, page = (entry & 0x000ffffffffff000ULL & ~mask) | (at & mask);
			if (shift > 30 || !pmap_valid_page((ppnum_t)(page >> 12))) {
				return false;
			}
			*out = ml_phys_read_double_64(page);
			return true;
		}
		table = entry & 0x000ffffffffff000ULL;
	}
}

static void
blade_watch_walk(struct blade_seen *s, task_t task, const x86_saved_state64_t *state)
{
	uint64_t at = state->rbp, next, back;

	s->frame[0] = state->isf.rip;
	s->depth = 1;
	while (s->depth < WATCH_DEPTH && at != 0 && (at & 7) == 0 && at < VM_MAX_USER_PAGE_ADDRESS - 16 &&
	    blade_peek(get_task_pmap(task), at, &next) && blade_peek(get_task_pmap(task), at + 8, &back) && back != 0) {
		s->frame[s->depth++] = back;
		if (next <= at) {
			break;
		}
		at = next;
	}
}

/* On each processor, as an interrupt. */
static void
blade_watch_cpu(__unused void *nothing)
{
	const int cpu = cpu_number();
	thread_t thread = current_thread();
	x86_saved_state_t *state = current_cpu_datap()->cpu_int_state;

	if (cpu >= WATCH_CPUS || state == NULL || get_threadtask(thread) != blade_watched || thread->machine.iss == NULL) {
		return;
	}
	struct blade_seen *s = &blade_seen_now[cpu];
	const x86_saved_state64_t *now = saved_state64(state);
	const bool user = (now->isf.cs & 3) != 0;
	s->kernel = user ? 0 : now->isf.rip;
	blade_watch_walk(s, blade_watched, user ? now : USER_REGS64(thread));
	s->thread = thread->thread_id;
}

static void
blade_watch_say(const char *how, const struct blade_seen *s)
{
	char line[500];
	size_t used = 0;

	line[0] = 0;
	for (uint32_t i = 0; i < s->depth; i++) {
		used += scnprintf(line + used, sizeof(line) - used, " %llx", s->frame[i]);
	}
	blade_say("w%s %llu %llx%s\n", how, s->thread, s->kernel, line);
}

static void
blade_watch_once(uint64_t recent)
{
	bzero(blade_seen_now, sizeof(blade_seen_now));
	(void)mp_cpus_call(CPUMASK_OTHERS, SYNC, blade_watch_cpu, NULL);        // all done before it is read, and before the task is let go
	for (int i = 0; i < WATCH_CPUS; i++) {
		if (blade_seen_now[i].thread) {
			blade_watch_say("R", &blade_seen_now[i]);
		}
	}
	thread_t thread;
	const uint64_t now = mach_absolute_time();
	task_lock(blade_watched);
	queue_iterate(&blade_watched->threads, thread, thread_t, task_threads) {
		struct blade_seen s = {.thread = thread->thread_id};
		if ((thread->state & (TH_RUN | TH_WAIT)) != TH_WAIT || now - thread->last_run_time > recent || thread->machine.iss == NULL ||
		    !thread_is_64bit_addr(thread)) {
			continue;
		}
		blade_watch_walk(&s, blade_watched, USER_REGS64(thread));
		if (s.depth > 2) {              /* not one of the idle pool */
			blade_watch_say("W", &s);
		}
	}
	task_unlock(blade_watched);
}

static void
blade_watch_sleep(uint64_t us)
{
	uint64_t deadline;
	clock_interval_to_deadline((uint32_t)us, NSEC_PER_USEC, &deadline);
	assert_wait_deadline((event_t)&blade_watched, THREAD_UNINT, deadline);
	thread_block(THREAD_CONTINUE_NULL);
}

static void
blade_watch_thread(__unused void *parameter, __unused wait_result_t result)
{
	uint64_t recent;

	nanoseconds_to_absolutetime(30 * NSEC_PER_MSEC, &recent);
	blade_watch_sleep(45 * USEC_PER_SEC);           /* not the start and the login */
	for (int windows = 0; windows < WATCH_WINDOWS;) {
		if (mach_absolute_time() - blade_frame_last > recent) {
			blade_watch_sleep(20000);
			continue;
		}
		task_t found = TASK_NULL, each;
		lck_mtx_lock(&tasks_threads_lock);
		queue_iterate(&tasks, each, task_t, tasks) {
			void *p = each != kernel_task ? get_bsdtask_info(each) : NULL;
			if (p != NULL && strcmp(proc_name_address(p), "WindowServer") == 0) {
				found = each;
				task_reference(found);
				break;
			}
		}
		lck_mtx_unlock(&tasks_threads_lock);
		if (found == TASK_NULL) {
			break;
		}
		blade_watched = found;
		blade_say("blade-watch window %d\n", windows++);
		for (int i = 0; i < 400; i++) {
			if (i % 50 == 0) {
				blade_say("wT %llu\n", mach_absolute_time());
			}
			blade_watch_once(recent);
			blade_watch_sleep(2000);
		}
		blade_watched = TASK_NULL;
		task_deallocate(found);
		blade_watch_sleep(3 * USEC_PER_SEC);
	}
	blade_say("blade-watch ends\n");
	thread_terminate(current_thread());
}

#include "wifi_log.inc"
#include "wifi_join.inc"

/*
 * What launchd does before its first message (boot-arg blade-start-watch=1): 13.6 s on 2026-12-23, and 18 of its first 26 s in the kernel.
 * Ten times a second for at most 30 s, launchd and then WindowServer: the kernel's and the program's addresses, running (R) or waiting (W), and the free memory.
 * By printf, so "log show" has it. Off without the boot-arg.
 */
static struct { uint64_t kernel[10], user[8]; uint32_t kernels, users; bool seen; } blade_first_now;

static uint32_t
blade_first_walk(pmap_t pmap, uint64_t at, bool kernel, uint64_t *to, uint32_t n, uint32_t most)
{
	uint64_t next, back;
	while (n < most && at != 0 && (at & 7) == 0 && (kernel ? at >= VM_MIN_KERNEL_ADDRESS : at < VM_MAX_USER_PAGE_ADDRESS - 16) &&
	    blade_peek(pmap, at, &next) && blade_peek(pmap, at + 8, &back) && back != 0) {
		to[n++] = back;
		if (next <= at) {
			break;
		}
		at = next;
	}
	return n;
}
static void
blade_first_user(const x86_saved_state64_t *state)
{
	blade_first_now.user[0] = state->isf.rip;
	blade_first_now.users = blade_first_walk(get_task_pmap(blade_watched), state->rbp, false, blade_first_now.user, 1, 8);
}
/* As an interrupt, on the processor that runs it. */
static void
blade_first_cpu(__unused void *nothing)
{
	thread_t thread = current_thread();
	x86_saved_state_t *state = current_cpu_datap()->cpu_int_state;

	if (state == NULL || get_threadtask(thread) != blade_watched || thread->machine.iss == NULL || blade_first_now.seen) {
		return;
	}
	blade_first_now.seen = true;
	const x86_saved_state64_t *now = saved_state64(state);
	if (now->isf.cs & 3) {
		blade_first_user(now);
		return;
	}
	blade_first_now.kernel[0] = now->isf.rip;
	blade_first_now.kernels = blade_first_walk(kernel_pmap, now->rbp, true, blade_first_now.kernel, 1, 10);
	blade_first_user(USER_REGS64(thread));
}
static void
blade_first_say(char how)
{
	char line[420];
	size_t used = 0;
	uint64_t ns;

	line[0] = 0;
	for (uint32_t i = 0; i < blade_first_now.kernels; i++) {
		used += scnprintf(line + used, sizeof(line) - used, " %x", (uint32_t)blade_first_now.kernel[i]);
	}
	used += scnprintf(line + used, sizeof(line) - used, " |");
	for (uint32_t i = 0; i < blade_first_now.users; i++) {
		used += scnprintf(line + used, sizeof(line) - used, " %llx", blade_first_now.user[i]);
	}
	absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
	printf("blade-first %llu %c %u%s\n", ns / NSEC_PER_MSEC, how, vm_page_free_count / 256, line);
}
/*
 * A start that stands still (27 Dec 2026: 58 programs, then nothing): what each thread of each program waits for. One line for a thread:
 * blade-stuck NAME[PID] number, state, what it waits for, how it goes on, its kernel addresses | its program's. Then the drivers that are busy.
 * Reads without the threads' locks: a thread that moves on meanwhile gives a wrong line, no more.
 */
extern void blade_tree_say(void);
static void
blade_stuck_say(void)
{
	char line[420];

	blade_say("blade-stuck: no WindowServer yet, the programs:\n");
	for (uint32_t skip = 0; skip < 400; skip++) {
		task_t each, task = TASK_NULL;
		uint32_t at = 0;
		lck_mtx_lock(&tasks_threads_lock);
		queue_iterate(&tasks, each, task_t, tasks) {
			if (at++ == skip) {
				task = each;
				task_reference(task);
				break;
			}
		}
		lck_mtx_unlock(&tasks_threads_lock);
		if (task == TASK_NULL) {
			break;
		}
		void *p = task != kernel_task ? get_bsdtask_info(task) : NULL;
		if (p != NULL) {
			thread_t thread;
			uint32_t number = 0;
			task_lock(task);
			queue_iterate(&task->threads, thread, thread_t, task_threads) {
				uint64_t kernel[12], user[6];
				uint32_t kernels = 0, users = 0;
				size_t used;
				const vm_offset_t stack = thread->kernel_stack;
				if (number >= 6) {
					break;
				}
				if ((thread->state & (TH_RUN | TH_WAIT)) == TH_WAIT && stack != 0) {
					kernels = blade_first_walk(kernel_pmap, STACK_IKS(stack)->k_rbp, true, kernel, 0, 12);
				}
				if (thread->machine.iss != NULL && thread_is_64bit_addr(thread)) {
					user[0] = USER_REGS64(thread)->isf.rip;
					users = blade_first_walk(get_task_pmap(task), USER_REGS64(thread)->rbp, false, user, 1, 6);
				}
				used = scnprintf(line, sizeof(line), "blade-stuck %s[%d] %u state %x event %llx next %llx", proc_name_address(p), proc_pid(p),
				    number++, thread->state, (uint64_t)thread->wait_event, (uint64_t)(uintptr_t)thread->continuation);
				for (uint32_t i = 0; i < kernels; i++) {
					used += scnprintf(line + used, sizeof(line) - used, " %x", (uint32_t)kernel[i]);
				}
				used += scnprintf(line + used, sizeof(line) - used, " |");
				for (uint32_t i = 0; i < users; i++) {
					used += scnprintf(line + used, sizeof(line) - used, " %llx", user[i]);
				}
				blade_say("%s\n", line);
			}
			task_unlock(task);
		}
		task_deallocate(task);
		blade_watch_sleep(100000);      /* the file takes 2 s a time: not more than it holds */
	}
	blade_say("blade-stuck: the drivers:\n");
	blade_tree_say();
	blade_say("blade-stuck ends\n");
}
static void
blade_first_thread(__unused void *parameter, __unused wait_result_t result)
{
	task_t each, server;
	thread_t thread;
	bool drawing = false;

	for (int i = 0; i < 300; i++) {
		blade_watch_sleep(100000);
		if (blade_watched == TASK_NULL) {
			lck_mtx_lock(&tasks_threads_lock);
			queue_iterate(&tasks, each, task_t, tasks) {
				void *p = each != kernel_task ? get_bsdtask_info(each) : NULL;
				if (p != NULL && strcmp(proc_name_address(p), "launchd") == 0) {
					blade_watched = each;           /* it never ends */
					task_reference(each);
					break;
				}
			}
			lck_mtx_unlock(&tasks_threads_lock);
			if (blade_watched == TASK_NULL) {
				continue;
			}
		}
		if (!drawing) {                 /* once WindowServer is there: what it waits for */
			server = TASK_NULL;
			lck_mtx_lock(&tasks_threads_lock);
			queue_iterate(&tasks, each, task_t, tasks) {
				void *p = each != kernel_task ? get_bsdtask_info(each) : NULL;
				if (p != NULL && strcmp(proc_name_address(p), "WindowServer") == 0) {
					server = each;
					task_reference(each);
					break;
				}
			}
			lck_mtx_unlock(&tasks_threads_lock);
			if (server != TASK_NULL) {
				drawing = true;
				blade_watched = server;         /* both references stay: two tasks, once a start */
				printf("blade-first WindowServer\n");
			}
		}
		if (!drawing && (i == 220 || i == 299)) {       /* two looks: what is the same in both really stands still */
			blade_stuck_say();
		}
		bzero(&blade_first_now, sizeof(blade_first_now));
		blade_first_cpu(NULL);
		(void)mp_cpus_call(CPUMASK_OTHERS, SYNC, blade_first_cpu, NULL);
		if (blade_first_now.seen) {
			blade_first_say('R');
			continue;
		}
		task_lock(blade_watched);
		if (!queue_empty(&blade_watched->threads)) {            /* its first thread */
			thread = (thread_t)queue_first(&blade_watched->threads);
			const vm_offset_t stack = thread->kernel_stack;
			if ((thread->state & (TH_RUN | TH_WAIT)) == TH_WAIT && stack != 0) {
				blade_first_now.kernels = blade_first_walk(kernel_pmap, STACK_IKS(stack)->k_rbp, true, blade_first_now.kernel, 0, 10);
			}
			if (thread->machine.iss != NULL && thread_is_64bit_addr(thread)) {
				blade_first_user(USER_REGS64(thread));
			}
		}
		task_unlock(blade_watched);
		blade_first_say('W');
	}
	blade_watched = TASK_NULL;
	printf("blade-first ends\n");
	thread_terminate(current_thread());
}
/*
 * Where the kernel spends its time: boot-arg blade-prof=1 adds sysctl debug.blade_prof. Written N (1 to 30, administrators only): every
 * millisecond for N seconds each processor notes where it is, by interrupt. Read: four addresses for each time it was in the kernel (its place
 * and three callers), in 32-bit halves; the first four numbers are: notes, moments in programs, moments at rest, seconds. tools/kernel_time.py.
 */
#define BLADE_PROF_MOST 65536
static uint32_t (*blade_prof_note)[4];
static uint32_t blade_prof_head[4], blade_prof_busy;

static void
blade_prof_cpu(__unused void *nothing)
{
	x86_saved_state_t *state = current_cpu_datap()->cpu_int_state;
	uint64_t frame[4] = { 0 };

	if ((current_thread()->state & TH_IDLE) != 0) {
		os_atomic_inc(&blade_prof_head[2], relaxed);
		return;
	}
	if (state == NULL) {
		return;
	}
	const x86_saved_state64_t *now = saved_state64(state);
	if (now->isf.cs & 3) {
		os_atomic_inc(&blade_prof_head[1], relaxed);
		return;
	}
	frame[0] = now->isf.rip;
	(void)blade_first_walk(kernel_pmap, now->rbp, true, frame, 1, 4);
	const uint32_t at = os_atomic_inc_orig(&blade_prof_head[0], relaxed);
	if (at < BLADE_PROF_MOST) {
		for (int i = 0; i < 4; i++) {
			blade_prof_note[at][i] = (uint32_t)frame[i];
		}
	}
}
static void
blade_prof_thread(void *seconds, __unused wait_result_t result)
{
	const uint32_t rounds = (uint32_t)(uintptr_t)seconds * 1000;

	for (uint32_t i = 0; i < rounds && blade_prof_head[0] < BLADE_PROF_MOST; i++) {
		(void)mp_cpus_call(CPUMASK_OTHERS, SYNC, blade_prof_cpu, NULL);
		blade_watch_sleep(1000);
	}
	os_atomic_store(&blade_prof_busy, 0, release);
	thread_terminate(current_thread());
}
/* For idle_sysctl.c. An errno. */
int blade_prof_begin(int seconds);
int
blade_prof_begin(int seconds)
{
	thread_t thread;

	if (seconds < 1 || seconds > 30) {
		return 22;                              /* EINVAL */
	}
	if (!os_atomic_cmpxchg(&blade_prof_busy, 0, 1, acquire)) {
		return 16;                              /* EBUSY */
	}
	if (blade_prof_note == NULL) {
		blade_prof_note = kalloc_data(BLADE_PROF_MOST * sizeof(*blade_prof_note), Z_WAITOK | Z_ZERO);
	}
	bzero(blade_prof_head, sizeof(blade_prof_head));
	blade_prof_head[3] = (uint32_t)seconds;
	if (blade_prof_note == NULL || kernel_thread_start(blade_prof_thread, (void *)(uintptr_t)seconds, &thread) != KERN_SUCCESS) {
		os_atomic_store(&blade_prof_busy, 0, release);
		return 12;                              /* ENOMEM */
	}
	thread_deallocate(thread);
	return 0;
}
/* The head and the notes with their size; false while it still measures. */
bool blade_prof_result(const void **head, const void **notes, size_t *size);
bool
blade_prof_result(const void **head, const void **notes, size_t *size)
{
	*head = blade_prof_head;
	*notes = blade_prof_note;
	*size = blade_prof_note ? MIN(blade_prof_head[0], BLADE_PROF_MOST) * sizeof(*blade_prof_note) : 0;
	return os_atomic_load(&blade_prof_busy, acquire) == 0;
}

void blade_first_start(void);
void
blade_first_start(void)
{
	uint32_t wanted = 0;
	thread_t thread;

	if (PE_parse_boot_argn("blade-start-watch", &wanted, sizeof(wanted)) && wanted &&
	    kernel_thread_start(blade_first_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
}

/* From boot_log.inc, when the log is there. */
void blade_watch_start(void);
void
blade_watch_start(void)
{
	uint32_t wanted = 0;
	thread_t thread;

	if (PE_parse_boot_argn("blade-airportd", &wanted, sizeof(wanted)) && wanted &&
	    kernel_thread_start(blade_airportd_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
	wanted = 0;
	if (PE_parse_boot_argn("blade-watch", &wanted, sizeof(wanted)) && wanted &&
	    kernel_thread_start(blade_watch_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
}

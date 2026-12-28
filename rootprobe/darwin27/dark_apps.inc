/*
 * Two things that kept a dark laptop busy (28 December 2026: lid closed 38 minutes, 17 W, the fan ran). Included by kern_exec.c (tools/root_mount.py).
 *
 * 1. Our screens stand outside macOS's power tree, so WindowServer does not know of the dark, and after 20 minutes the moving screen saver starts under
 *    the closed lid: a film decoder at more than one core. While the built-in screen is really off (screen_dark.inc) its programs are paused the way
 *    pid_suspend() does it, and go on before the light. Nothing else is paused.
 * 2. A program that blade-skip refuses is asked for again by launchd every second. The refusal now reaches xpcproxy, launchd's helper, only after a minute.
 */
extern unsigned int blade_screen_is_dark(void);
extern char *proc_name_address(void *p);
extern void blade_apps_dark(void);
extern void blade_apps_lit(void);

enum { BLADE_PAUSED = 8, BLADE_REFUSED = 8, BLADE_REFUSE_AFTER = 180, BLADE_REFUSE_REST = 60 };
struct blade_paused { int pid; uint64_t unique; };
static struct blade_paused blade_paused[BLADE_PAUSED];
static unsigned int blade_paused_count;
static LCK_MTX_DECLARE_ATTR(blade_paused_lock, &proc_lck_grp, &proc_lck_attr);

/* The kernel keeps the first 16 letters of a name. */
static bool
blade_dark_app(const char *name)
{
	static const char *const names[] = { "WallpaperAerialsExtension", "legacyScreenSaver", "ScreenSaverEngine" };

	for (unsigned int i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		if (strncmp(name, names[i], MAXCOMLEN) == 0) {
			return true;
		}
	}
	return false;
}

static int
blade_app_pause(proc_t p, __unused void *arg)
{
	task_t task;

	if (blade_paused_count >= BLADE_PAUSED || !blade_dark_app(proc_name_address(p)) || (task = proc_task(p)) == TASK_NULL) {
		return PROC_RETURNED;
	}
	task_reference(task);
	if (task_pidsuspend(task) == KERN_SUCCESS) {            /* fails if it is paused already, by us or by macOS: then it is not ours to wake */
		blade_paused[blade_paused_count].pid = proc_pid(p);
		blade_paused[blade_paused_count++].unique = proc_uniqueid(p);
	}
	task_deallocate(task);
	return PROC_RETURNED;
}

/* Every few seconds while it is dark: a new one may have started. */
void
blade_apps_dark(void)
{
	lck_mtx_lock(&blade_paused_lock);
	if (blade_screen_is_dark()) {                           /* under the lock: the light coming on waits for it and then wakes them all */
		proc_iterate(PROC_ALLPROCLIST, blade_app_pause, NULL, NULL, NULL);
	}
	lck_mtx_unlock(&blade_paused_lock);
}

void
blade_apps_lit(void)
{
	lck_mtx_lock(&blade_paused_lock);
	while (blade_paused_count != 0) {
		const struct blade_paused *a = &blade_paused[--blade_paused_count];
		proc_t p = proc_find(a->pid);
		if (p == PROC_NULL) {
			continue;                               /* it ended */
		}
		task_t task = proc_uniqueid(p) == a->unique ? proc_task(p) : TASK_NULL;
		if (task != TASK_NULL) {
			task_reference(task);
			(void)task_pidresume(task);
			task_deallocate(task);
		}
		proc_rele(p);
	}
	lck_mtx_unlock(&blade_paused_lock);
}

/* ---- the refusal */
static uint64_t blade_refused[BLADE_REFUSED];                   /* threads whose program was just refused */

static void
blade_refuse(void)
{
	const uint64_t me = thread_tid(current_thread());

	if (strcmp(proc_name_address(current_proc()), "xpcproxy") != 0) {
		return;
	}
	for (int i = 0; i < BLADE_REFUSED; i++) {
		uint64_t none = 0;
		if (__atomic_compare_exchange_n(&blade_refused[i], &none, me, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
			return;
		}
	}
}

/* At the very end of posix_spawn, when nothing of the start is held any more. A signal ends the wait, so a shutdown does not wait for it. */
static void
blade_refuse_rest(bool replaces)
{
	const uint64_t me = thread_tid(current_thread());
	bool found = false;

	for (int i = 0; i < BLADE_REFUSED; i++) {
		uint64_t mine = me;
		found |= __atomic_compare_exchange_n(&blade_refused[i], &mine, 0, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
	}
	if (found && replaces) {
		struct timeval up;
		microuptime(&up);
		if (up.tv_sec >= BLADE_REFUSE_AFTER) {          /* the start itself stays as it was */
			static int never;
			(void)tsleep(&never, PWAIT | PCATCH, "bladerefuse", BLADE_REFUSE_REST * hz);
		}
	}
}

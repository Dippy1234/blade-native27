/*
 * The Wi-Fi family's own messages, in our boot log. collection_probe.py binds its CCLogStream calls to these. Included in threads.c.
 * A format that speaks of a network's name or a key is written without its values. The calls that print keys and packets
 * (CCLogStream::log) go to blade_cc_nothing: the answer "yes" below would otherwise let them through.
 */
static uint32_t blade_cc_lines;

static bool
blade_cc_private(const char *format)
{
	static const char *const words[] = {"ssid", "key", "pmk", "psk", "password", "nonce", "network name"};
	if (strnstr(format, "lowerAuth = %s, upperAuth = %s", strlen(format)) != NULL) {
		return false;                   /* names of login and key types only */
	}
	for (const char *at = format; *at; at++) {
		for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
			if (strncasecmp(at, words[i], strlen(words[i])) == 0) {
				return true;
			}
		}
	}
	return false;
}

static void
blade_cc_write(const char *format, va_list list)
{
	char text[420];

	if (os_atomic_inc(&blade_cc_lines, relaxed) > 6000) {
		return;
	}
	if (blade_cc_private(format)) {
		blade_say("blade-wcl (values left out) %s%s", format, strchr(format, '\n') ? "" : "\n");
		return;
	}
	vsnprintf(text, sizeof(text), format, list);
	blade_say("blade-wcl %s%s", text, strchr(text, '\n') ? "" : "\n");
}

bool blade_cc_should(void *stream, int level);
bool
blade_cc_should(__unused void *stream, int level)
{
	return level <= 6;
}

void blade_cc_log(void *stream, const char *format, ...);
void
blade_cc_log(__unused void *stream, const char *format, ...)
{
	va_list list;
	va_start(list, format);
	blade_cc_write(format, list);
	va_end(list);
}

void blade_cc_log_if(void *stream, uint64_t which, const char *format, ...);
void
blade_cc_log_if(__unused void *stream, __unused uint64_t which, const char *format, ...)
{
	va_list list;
	va_start(list, format);
	blade_cc_write(format, list);
	va_end(list);
}

void blade_cc_nothing(void);
void
blade_cc_nothing(void)
{
}

/* What airportd's threads wait for, program and kernel side, every 15 s for 5 minutes. Addresses only. */
static void
blade_airportd_once(task_t task)
{
	thread_t thread;
	int shown = 0;

	task_lock(task);
	queue_iterate(&task->threads, thread, thread_t, task_threads) {
		struct blade_seen s = {.thread = thread->thread_id};
		char line[560] = "";
		size_t used = 0;
		const vm_offset_t stack = thread->kernel_stack;

		if ((thread->state & (TH_RUN | TH_WAIT)) != TH_WAIT || thread->machine.iss == NULL || !thread_is_64bit_addr(thread)) {
			continue;
		}
		blade_watch_walk(&s, task, USER_REGS64(thread));
		if (s.depth < 4 || ++shown > 40) {      /* the idle pool */
			continue;
		}
		for (uint32_t i = 0; i < s.depth; i++) {
			used += scnprintf(line + used, sizeof(line) - used, " %llx", s.frame[i]);
		}
		blade_say("aU %llu%s\n", s.thread, line);
		if (stack == 0) {
			continue;                       /* waits without a kernel stack: an ordinary message wait */
		}
		used = 0;
		line[0] = 0;
		vm_offset_t at = STACK_IKS(stack)->k_rbp;
		for (int i = 0; i < 20 && (at & 7) == 0 && at >= stack && at < stack + kernel_stack_size - 16; i++) {
			const uint64_t *frame = (const uint64_t *)at;
			used += scnprintf(line + used, sizeof(line) - used, " %llx", frame[1]);
			if (frame[0] <= at) {
				break;
			}
			at = frame[0];
		}
		blade_say("aK %llu%s\n", s.thread, line);
	}
	task_unlock(task);
}

static void
blade_airportd_thread(__unused void *parameter, __unused wait_result_t result)
{
	for (int round = 0; round < 20; round++) {
		task_t found = TASK_NULL, each;
		blade_watch_sleep(15 * USEC_PER_SEC);
		lck_mtx_lock(&tasks_threads_lock);
		queue_iterate(&tasks, each, task_t, tasks) {
			void *p = each != kernel_task ? get_bsdtask_info(each) : NULL;
			if (p != NULL && strcmp(proc_name_address(p), "airportd") == 0) {
				found = each;
				task_reference(found);
				break;
			}
		}
		lck_mtx_unlock(&tasks_threads_lock);
		if (found != TASK_NULL) {
			blade_say("blade-airportd round %d\n", round);
			blade_airportd_once(found);
			task_deallocate(found);
		}
	}
	thread_terminate(current_thread());
}

/*
 * System calls that macOS 27 put into slots which were empty in macOS 26 (found by comparing the numbers in 27.3.1's libsystem_kernel with
 * syscalls.master, 2026-12-23). An empty slot kills the program (SIGSYS): curl, and whatever uses its library, died in pipe2 as soon as it opened a
 * connection. Three are made here from the kernel's own calls. The other five answer "not available", which a program can handle.
 * Inside nosys() (bsd/kern/subr_xxx.c): the slot has no argument count, so the arguments are read from the program's registers.
 */
#include <sys/fcntl.h>
#include <mach/thread_status.h>
extern void *find_user_regs(thread_t);

enum { BLADE_PIPE2 = 148, BLADE_DUP3 = 149, BLADE_FCHFLAGSAT = 214, BLADE_GETUMASK = 215, BLADE_AIO_READV = 246, BLADE_AIO_WRITEV = 247,
       BLADE_FSCTLAT = 249, BLADE_GUARDED_FTRUNCATE = 352 };

static int
blade_fd_flags(struct proc *p, int fd, int flags)
{
	int32_t unused[2] = {0, 0};
	int error = 0;

	if (flags & (O_CLOEXEC | O_CLOFORK)) {
		struct fcntl_args a;
		bzero(&a, sizeof(a));
		a.fd = fd;
		a.cmd = F_SETFD;
		a.arg = ((flags & O_CLOEXEC) ? FD_CLOEXEC : 0) | ((flags & O_CLOFORK) ? FD_CLOFORK : 0);
		error = sys_fcntl(p, &a, unused);
	}
	if (!error && (flags & O_NONBLOCK)) {
		struct fcntl_args a;
		bzero(&a, sizeof(a));
		a.fd = fd;
		a.cmd = F_SETFL;
		a.arg = O_NONBLOCK;
		error = sys_fcntl(p, &a, unused);
	}
	return error;
}

static void
blade_fd_close(struct proc *p, int fd)
{
	struct close_args a;
	int32_t unused[2] = {0, 0};

	bzero(&a, sizeof(a));
	a.fd = fd;
	(void)sys_close(p, &a, unused);
}

/* true: done, *error is the answer */
static bool
blade_new_call(struct proc *p, int32_t *retval, int *error)
{
	struct uthread *u = current_uthread();
	x86_saved_state_t *state = (x86_saved_state_t *)find_user_regs(current_thread());

	if (!u || !state || !is_saved_state64(state)) {
		return false;
	}
	const x86_saved_state64_t *r = saved_state64(state);
	switch (u->syscall_code) {
	case BLADE_PIPE2: {                             /* (int fds[2], int flags); the library stores the two numbers itself */
		const int flags = (int)r->rsi;
		if (flags & ~(O_CLOEXEC | O_CLOFORK | O_NONBLOCK)) {
			*error = EINVAL;
			return true;
		}
		*error = pipe(p, NULL, retval);
		if (*error) {
			return true;
		}
		const int one = retval[0], two = retval[1];
		*error = blade_fd_flags(p, one, flags);
		if (!*error) {
			*error = blade_fd_flags(p, two, flags);
		}
		if (*error) {
			blade_fd_close(p, one);
			blade_fd_close(p, two);
		}
		return true;
	}
	case BLADE_DUP3: {                              /* (int from, int to, int flags) */
		const int from = (int)r->rdi, to = (int)r->rsi, flags = (int)r->rdx;
		if (from == to || (flags & ~(O_CLOEXEC | O_CLOFORK))) {
			*error = EINVAL;
			return true;
		}
		struct dup2_args a;
		bzero(&a, sizeof(a));
		a.from = (u_int)from;
		a.to = (u_int)to;
		*error = sys_dup2(p, &a, retval);
		if (!*error) {
			*error = blade_fd_flags(p, to, flags);
		}
		return true;
	}
	case BLADE_GETUMASK:
		retval[0] = p->p_fd.fd_cmask;
		*error = 0;
		return true;
	case BLADE_FCHFLAGSAT:
	case BLADE_AIO_READV:
	case BLADE_AIO_WRITEV:
	case BLADE_FSCTLAT:
	case BLADE_GUARDED_FTRUNCATE:
		*error = ENOSYS;
		return true;
	default:
		return false;
	}
}

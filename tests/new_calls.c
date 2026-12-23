// macOS 27's new system calls on the running kernel (rootprobe/darwin27/new_calls.inc). Before: the first one killed the program (SIGSYS, 140).
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dlfcn.h>
static int bad;
#define CHECK(w, x) do { int ok_ = (x); printf("%-46s %s\n", w, ok_ ? "right" : "WRONG"); bad += !ok_; } while (0)
int main(void)
{
	int (*p2)(int *, int) = (int (*)(int *, int))dlsym(RTLD_DEFAULT, "pipe2");
	int (*d3)(int, int, int) = (int (*)(int, int, int))dlsym(RTLD_DEFAULT, "dup3");
	mode_t (*um)(void) = (mode_t (*)(void))dlsym(RTLD_DEFAULT, "getumask");
	int f[2] = {-1, -1};
	char b[4] = "";
	if (!p2 || !d3) { puts("this macOS has no pipe2"); return 0; }
	setvbuf(stdout, NULL, _IONBF, 0);
	CHECK("pipe2 makes a pipe", p2(f, O_CLOEXEC | O_NONBLOCK) == 0 && f[0] > 2 && f[1] > 2);
	CHECK("what goes in comes out", write(f[1], "abc", 3) == 3 && read(f[0], b, 3) == 3 && !strcmp(b, "abc"));
	CHECK("closed on exec, both ends", (fcntl(f[0], F_GETFD) & FD_CLOEXEC) && (fcntl(f[1], F_GETFD) & FD_CLOEXEC));
	CHECK("does not wait when empty", read(f[0], b, 1) == -1 && errno == EAGAIN);
	CHECK("a wrong flag is refused", p2(f + 0, 0x40000000) == -1 && errno == EINVAL);
	CHECK("dup3 to a number", d3(1, 77, O_CLOEXEC) == 77 && (fcntl(77, F_GETFD) & FD_CLOEXEC));
	CHECK("dup3 to itself is refused", d3(1, 1, 0) == -1 && errno == EINVAL);
	if (um) { umask(027); CHECK("getumask", um() == 027); }
	puts(bad ? "FAILED" : "all right");
	return bad;
}

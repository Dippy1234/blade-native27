// What Node.js does at its start (every Electron app): block all signals, make a thread, put the signals back. The thread must run. The program must read its own mask back unchanged.
#include <malloc/malloc.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static volatile int ran; static int order(const void *a, const void *b) { return *(int *)a - *(int *)b; }
static size_t sized(malloc_zone_t *z, const void *p) { return 77; }
static malloc_zone_t zone; // a plain pointer to ARM code inside a structure: Intel code that calls it arrives through a fault
static void *work(void *x) { zone.size = sized; zone.version = 4; zone.zone_name = "test"; malloc_zone_register(&zone); int own; size_t n = malloc_size(&own); malloc_zone_unregister(&zone); if (n != 77) { printf("wrong size %zu\n", n); } int v[5] = {5, 2, 4, 1, 3}; qsort(v, 5, 4, order); sigset_t m; pthread_sigmask(SIG_BLOCK, 0, &m); ran = v[0] == 1 && v[4] == 5 ? 1 : 2; return (void *)(long)(sigismember(&m, SIGTERM) == 1); }
int main(void) {
	sigset_t all, was, now; sigfillset(&all); pthread_t t; void *r = 0; pthread_sigmask(SIG_SETMASK, &all, &was);
	pthread_sigmask(SIG_BLOCK, 0, &now); printf("own mask read back: %d %d %d\n", sigismember(&now, SIGSEGV), sigismember(&now, SIGBUS), sigismember(&now, SIGTERM));
	pthread_create(&t, 0, work, 0); pthread_sigmask(SIG_SETMASK, &was, &now); printf("old mask: %d %d\n", sigismember(&now, SIGSEGV), sigismember(&was, SIGSEGV));
	pthread_sigmask(SIG_BLOCK, 0, &now); printf("after: %d %d\n", sigismember(&now, SIGSEGV), sigismember(&now, SIGTERM));
	for (int i = 0; i < 300 && !ran; i++) usleep(10000);
	if (!ran) { puts("the thread never ran"); fflush(stdout); _exit(1); }
	pthread_join(t, &r); printf("the thread ran: %d, with SIGTERM blocked: %ld\n", ran, (long)r); return ran != 1; }

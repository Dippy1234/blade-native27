// The two faults of 26 December in the translator's own library, seen from an Intel program: a name lookup must not touch malloc, and an Intel library that
// blocks every signal must leave SIGSEGV and SIGBUS open (a call into ARM code arrives as one of them, and macOS runs a blocked fault for ever).
#include <dlfcn.h>
#include <malloc/malloc.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
extern int hao_identity_mask_hook(void (*)(int), void (*)(void));
extern void *hao_identity_bundle_hooks(void *, void *, void *, void *);
static volatile pthread_t inside; static int made, wrong;
typedef void malloc_logger_t(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern malloc_logger_t *malloc_logger;      // libsystem_malloc tells it of every request
static void logger(uint32_t t, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t r, uint32_t n) { if (inside && pthread_equal(inside, pthread_self())) made++; }
static int sym(void *h, const char *n, void **a) { return -1; }
static void *look(void *x) { inside = pthread_self(); void *p = dlsym(RTLD_DEFAULT, "getpid"); inside = 0; if (!p) wrong |= 1; return 0; }
static void nothing(void) {}
int main(void) {
	pthread_t t; void *fn = dlsym(RTLD_DEFAULT, "hao_in_code_cache"); if (!fn) { puts("no libhao"); return 2; }
	hao_identity_bundle_hooks(0, sym, 0, 0); malloc_logger = logger; pthread_create(&t, 0, look, 0); pthread_join(t, 0); malloc_logger = 0;
	if (made) { printf("a lookup used malloc %d times\n", made); wrong |= 2; }
	hao_identity_mask_hook((void (*)(int))fn, nothing);
	sigset_t all, was, now; sigfillset(&all);
	for (int k = 0; k < 2; k++) { (k ? sigprocmask : pthread_sigmask)(SIG_BLOCK, &all, &was); pthread_sigmask(SIG_BLOCK, 0, &now);
		if (sigismember(&now, SIGSEGV) || sigismember(&now, SIGBUS)) { printf("%d: a fault signal is blocked\n", k); wrong |= 4; }
		if (!sigismember(&now, SIGTERM) || !sigismember(&now, SIGINT)) { printf("%d: the others must be blocked\n", k); wrong |= 8; }
		pthread_sigmask(SIG_SETMASK, &was, 0); }
	puts(wrong ? "WRONG" : "right"); return wrong;
}

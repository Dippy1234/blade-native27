/* Thread-local variables of an ARM program: right in every thread, while signals come in, and fast. */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
static __thread volatile long a = 5, b; static __thread char big[70000]; static __thread int seen;
enum { N = 300000 };
static volatile int bad; static volatile long hits;
__attribute__((noinline)) static volatile long *pa(void) { __asm__ volatile(""); return &a; }
__attribute__((noinline)) static volatile long *pb(void) { __asm__ volatile(""); return &b; }
static void on(int s) { *pb() += 0; seen++; hits++; if (*pa() < 5) bad = 1; }
static void *work(void *v)
{
    long id = (long)v, sum = 0;
    if (a != 5 || b || big[69999]) bad = 2;
    a = 5 + id; big[id] = (char)id;
    volatile long *mine = pa();
    for (long k = 0; k < N; k++) { (*pb())++; if (pa() != mine || *mine != 5 + id) bad = 3; sum += *pa(); }
    if (b != N || sum != N * (5 + id) || big[id] != (char)id) bad = 4;
    return (void *)mine;
}
int main(void)
{
    signal(SIGALRM, on);
    struct itimerval t = {{0, 300}, {0, 300}}; setitimer(ITIMER_REAL, &t, 0);
    for (int r = 0; r < 4; r++) {
        pthread_t p[8]; void *at[8];
        for (long k = 0; k < 8; k++) pthread_create(&p[k], 0, work, (void *)(k + 1));
        for (int k = 0; k < 8; k++) pthread_join(p[k], &at[k]);
    }
    memset(&t, 0, sizeof t); setitimer(ITIMER_REAL, &t, 0);
    struct timespec x, y; clock_gettime(CLOCK_MONOTONIC, &x);
    for (long k = 0; k < 5000000; k++) (*pb())++;
    clock_gettime(CLOCK_MONOTONIC, &y);
    fprintf(stderr, "%.1f ns each, %s\n", ((y.tv_sec - x.tv_sec) * 1e9 + (y.tv_nsec - x.tv_nsec)) / 5e6, hits > 20 ? "signals came" : "no signals");
    puts(bad ? "WRONG" : "all right"); return bad;
}

// Mesa's state table as it works on macOS: one plain reservation, no file. The functions are cut out of anv_allocator.c
// by tests/gpu/run.sh. Many threads take entries while it grows.
#define _GNU_SOURCE
#include <assert.h>
#include <limits.h>
#include <linux/futex.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <vulkan/vulkan.h>
#define BLOCK_POOL_MEMFD_SIZE (1ul << 30)
#define PAGE_SIZE 4096
#define MAX2(a, b) ((a) > (b) ? (a) : (b))
#define align(v, a) (((v) + (a) - 1) & ~((a) - 1))
#define vk_error(d, e) ((void)(d), (e))
#define vk_errorf(d, e, ...) ((void)(d), (e))
struct anv_device;
struct u_vector { void *item[8]; int n; };
static int u_vector_init(struct u_vector *v, int n, int size) { (void)n; (void)size; v->n = 0; return 1; }
static void *u_vector_add(struct u_vector *v) { return v->n < 8 ? v->item[v->n++] = calloc(1, 64) : NULL; }
static void u_vector_finish(struct u_vector *v) { while (v->n) free(v->item[--v->n]); }
#define u_vector_foreach(c, v) for (int i_ = 0; i_ < (v)->n && ((c) = (v)->item[i_]); i_++)
struct anv_state { int64_t offset; uint32_t alloc_size, idx; void *map; };
struct anv_free_entry { uint32_t next; struct anv_state state; };
struct anv_block_state { union { struct { uint32_t next, end; }; uint64_t u64; }; };
struct anv_state_table { struct anv_device *device; int fd; struct anv_free_entry *map; uint32_t size; uint64_t max_size;
	struct anv_block_state state; struct u_vector cleanups; };
static int os_create_anonymous_file(int64_t size, const char *name) { (void)size; (void)name; abort(); }
static void futex_wake(uint32_t *at, int n) { syscall(SYS_futex, at, FUTEX_WAKE, n, NULL, NULL, 0); }
static void futex_wait(uint32_t *at, uint32_t v, void *t) { (void)t; syscall(SYS_futex, at, FUTEX_WAIT, v, NULL, NULL, 0); }
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "table_part.inc"
enum { THREADS = 8, EACH = 200000 };
static struct anv_state_table table;
static uint8_t *seen;
static void *take(void *)
{
	for (int i = 0; i < EACH; i++) {
		uint32_t at;
		if (anv_state_table_add(&table, &at, 1) != VK_SUCCESS) abort();
		if (table.map[at].state.idx != at || __atomic_exchange_n(&seen[at], 1, __ATOMIC_SEQ_CST)) abort();
		table.map[at].next = ~at;
	}
	return NULL;
}
int main(void)
{
	pthread_t t[THREADS];
	seen = calloc(THREADS * EACH * 2, 1);
	if (anv_state_table_init(&table, NULL, 64) != VK_SUCCESS || table.fd != -1) return 1;
	struct anv_free_entry *first = table.map;
	for (int i = 0; i < THREADS; i++) pthread_create(&t[i], NULL, take, NULL);
	for (int i = 0; i < THREADS; i++) pthread_join(t[i], NULL);
	// Mesa skips one entry each time the table grows: count those that were handed out, each exactly once (take).
	uint32_t given = 0, right = 0;
	for (uint32_t i = 0; i < THREADS * EACH * 2 && i < table.size / sizeof(*first); i++) {
		given += seen[i];
		right += seen[i] && table.map[i].state.idx == i && table.map[i].next == ~i;
	}
	const bool good = given == THREADS * EACH && right == given && table.map == first && table.cleanups.n == 1;
	anv_state_table_finish(&table);
	free(seen);
	printf("state table check %s: %u of %d entries right\n", good ? "passed" : "FAILED", right, THREADS * EACH);
	return !good;
}

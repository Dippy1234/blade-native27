/*
 * What Mesa's Intel driver asks of a kernel, as Linux' xe driver answers it: memory objects, address spaces (four levels of
 * tables), queues and sync objects. No hardware and no IOKit here, so tests/gpu runs the real Mesa against this file on Arch.
 *
 * The including file gives: gpu_alloc/gpu_free (zeroed memory), gpu_in/gpu_out (caller's memory, 0 or an errno),
 * gpu_table_page (a zeroed table page and its physical address; kept forever, reused here), gpu_flush, gpu_pages_make,
 * gpu_pages_user, gpu_pages_physical, gpu_pages_free, gpu_lock, gpu_unlock, gpu_sleep (0, EINTR or ETIME; the lock is held
 * again after it), gpu_wake, gpu_now (nanoseconds), gpu_facts, and gpu_queue_make/gpu_queue_free for the engine's side.
 *
 * One engine runs one list at a time, in the order they came. So "finished" is one number, gpu_done, and a fence is the
 * number of a list: 0 is always finished. Every function below is called with the lock held unless it says otherwise.
 */
#pragma once

struct gpu_object { int refs; struct gpu_pages *pages; uint64_t size; bool user, screen; };       // screen: of the program that draws the desktop
struct gpu_binding { uint64_t start, end, offset; struct gpu_object *object; };  // object: none for "reads as zero"
struct gpu_node { uint64_t *entry; uint64_t physical; struct gpu_node **child; };
struct gpu_vm {
	int refs;
	struct gpu_node *top;
	struct gpu_binding *binding;
	uint32_t count, capacity;
};
struct gpu_queue {
	int refs;
	struct gpu_vm *space;        // none for a queue that only binds
	uint64_t last;
	bool banned, video;             // video: its lists go to the decoder
	void *engine;
};
struct gpu_point { uint64_t point, fence; };
struct gpu_sync {
	int refs;
	bool has;                       // a fence was given
	uint64_t fence, value;          // the plain one; the highest finished point
	struct gpu_point *point;        // rising, not yet known to be finished
	uint32_t count, capacity;
};
struct gpu_job { uint64_t fence, address; struct gpu_queue *queue; };

enum gpu_kind { GPU_NONE, GPU_OBJECT, GPU_SPACE_OF, GPU_QUEUE, GPU_SYNC };
struct gpu_slot { void *it; enum gpu_kind kind; };
struct gpu_client { struct gpu_slot *slot; uint32_t count, hint; void *task; bool closed; uint64_t held; struct gpu_client *next; int pid; bool screen; };  // held: bytes behind its handles; next and pid are for the log; screen: it draws the desktop

enum { GPU_JOBS = 256, GPU_HANDLES = 1 << 20 };
static struct gpu_job gpu_jobs[GPU_JOBS];
static uint64_t gpu_last, gpu_done, gpu_taken;  // numbers of lists: given out, finished, handed to the engine

// Memory the engine may still be using goes when the lists given out so far are finished.
struct gpu_retired { struct gpu_retired *next; struct gpu_object *object; uint64_t fence; };
static struct gpu_retired *gpu_retired_first, **gpu_retired_last = &gpu_retired_first;
static uint64_t gpu_total, gpu_user_total;      // bytes in GEM objects / userptr mappings
static uint64_t gpu_screen_total;               // the desktop's part of gpu_total
static struct { uint32_t count; int pid; uint64_t size, held; } gpu_refused;    // the last program that was told no
struct gpu_spare { struct gpu_spare *next; uint64_t physical; };
static struct gpu_spare *gpu_spares;
static struct gpu_node gpu_scratch[4];  // [0] a page, [1] a table full of it, [2] and [3] the same one level up

enum { PTE_PRESENT = 3, PTE_NULL = 1 << 9 };

static void *
gpu_grow(void *old, uint32_t have, uint32_t want, size_t each)
{
	void *now = gpu_alloc(want * each);
	if (now && old) {
		memcpy(now, old, have * each);
		gpu_free(old, have * each);
	}
	return now;
}

/* ---- memory ---- */

static void
gpu_object_put(struct gpu_object *o)
{
	if (--o->refs == 0) {
		if (o->user) {
			gpu_user_total -= o->size;
		} else {
			gpu_total -= o->size;
			gpu_screen_total -= o->screen ? o->size : 0;
		}
		gpu_pages_free(o->pages);
		gpu_free(o, sizeof(*o));
	}
}

static void
gpu_object_retire(struct gpu_object *o)
{
	struct gpu_retired *r;

	r = (struct gpu_retired *)gpu_alloc(sizeof(*r));
	if (!r) {
		if (gpu_done >= gpu_last) {
			gpu_object_put(o);
		}
		return;                 // lost, which is better than memory that changes hands under the engine
	}
	r->object = o;
	r->fence = gpu_last;
	*gpu_retired_last = r;
	gpu_retired_last = &r->next;
}

static void
gpu_collect(void)
{
	struct gpu_retired *ready = NULL, **tail = &ready, *dead = NULL;

	while (gpu_retired_first && gpu_retired_first->fence <= gpu_done) {
		struct gpu_retired *r = gpu_retired_first;
		gpu_retired_first = r->next;
		r->next = NULL;
		*tail = r;
		tail = &r->next;
	}
	if (!gpu_retired_first) {
		gpu_retired_last = &gpu_retired_first;
	}
	while (ready) {
		struct gpu_retired *r = ready;
		ready = r->next;
		if (--r->object->refs == 0) {
			if (r->object->user) {
				gpu_user_total -= r->object->size;
			} else {
				gpu_total -= r->object->size;
				gpu_screen_total -= r->object->screen ? r->object->size : 0;
			}
			r->next = dead;
			dead = r;
		} else {
			gpu_free(r, sizeof(*r));
		}
	}
	if (!dead) {
		return;
	}
	gpu_unlock();
	while (dead) {
		struct gpu_retired *r = dead;
		dead = r->next;
		gpu_pages_free(r->object->pages);
		gpu_free(r->object, sizeof(*r->object));
		gpu_free(r, sizeof(*r));
	}
	gpu_lock();
}

/* ---- address spaces ---- */

static bool
gpu_page_take(uint64_t **entry, uint64_t *physical)
{
	if (gpu_spares) {
		struct gpu_spare *s = gpu_spares;
		gpu_spares = s->next;
		*physical = s->physical;
		*entry = (uint64_t *)s;
		memset(s, 0, 4096);
		return true;
	}
	*entry = gpu_table_page(physical);
	return *entry != NULL;
}

static bool
gpu_scratch_make(void)
{
	for (int i = 0; i < 4; i++) {
		if (gpu_scratch[i].entry) {
			continue;
		}
		uint64_t *page;
		if (!gpu_page_take(&page, &gpu_scratch[i].physical)) {
			return false;
		}
		for (int k = 0; i && k < 512; k++) {
			page[k] = gpu_scratch[i - 1].physical | PTE_PRESENT;
		}
		gpu_flush(page, 4096);
		gpu_scratch[i].entry = page;
	}
	return true;
}

// level: 3 for the top, 0 for the one that names pages. Empty entries lead to the scratch page.
static struct gpu_node *
gpu_node_make(int level)
{
	struct gpu_node *n = (struct gpu_node *)gpu_alloc(sizeof(*n));

	if (!n) {
		return NULL;
	}
	if ((level && !(n->child = (struct gpu_node **)gpu_alloc(512 * sizeof(n->child[0])))) || !gpu_page_take(&n->entry, &n->physical)) {
		if (n->child) {
			gpu_free(n->child, 512 * sizeof(n->child[0]));
		}
		gpu_free(n, sizeof(*n));
		return NULL;
	}
	for (int i = 0; i < 512; i++) {
		n->entry[i] = gpu_scratch[level].physical | PTE_PRESENT;
	}
	gpu_flush(n->entry, 4096);
	return n;
}

static void
gpu_node_free(struct gpu_node *n)
{
	struct gpu_spare *s = (struct gpu_spare *)(void *)n->entry;
	uint64_t physical = n->physical;

	if (n->child) {
		for (int i = 0; i < 512; i++) {
			if (n->child[i]) {
				gpu_node_free(n->child[i]);
			}
		}
		gpu_free(n->child, 512 * sizeof(n->child[0]));
	}
	gpu_free(n, sizeof(*n));
	s->physical = physical;
	s->next = gpu_spares;
	gpu_spares = s;
}

// The table that holds the entries of `address`.
static struct gpu_node *
gpu_leaf(struct gpu_vm *space, uint64_t address, bool make)
{
	struct gpu_node *n = space->top;

	for (int level = 3; level > 0; level--) {
		uint32_t at = address >> (12 + 9 * level) & 511;
		if (!n->child[at]) {
			struct gpu_node *c = make ? gpu_node_make(level - 1) : NULL;
			if (!c) {
				return NULL;
			}
			n->child[at] = c;
			n->entry[at] = c->physical | PTE_PRESENT;
			gpu_flush(&n->entry[at], 8);
		}
		n = n->child[at];
	}
	return n;
}

// Points a range at an object, at nothing (b->object none) or, with b none, at the scratch page again.
static bool
gpu_write_range(struct gpu_vm *space, uint64_t start, uint64_t end, const struct gpu_binding *b)
{
	while (start < end) {
		struct gpu_node *leaf = gpu_leaf(space, start, b != NULL);
		uint64_t stop = (start | 0x1fffff) + 1;
		if (stop > end) {
			stop = end;
		}
		if (!leaf) {
			if (b) {
				return false;
			}
			start = stop;
			continue;
		}
		uint32_t first = start >> 12 & 511, n = (uint32_t)((stop - start) >> 12);
		for (uint32_t i = 0; i < n; i++) {
			uint64_t entry = gpu_scratch[0].physical | PTE_PRESENT;
			if (b && !b->object) {
				entry = PTE_NULL | PTE_PRESENT;
			} else if (b) {
				uint64_t physical = gpu_pages_physical(b->object->pages, start + (uint64_t)i * 4096 - b->start + b->offset);
				if (!physical || (physical & 4095) || physical >> 39) {
					return false;
				}
				entry = physical | PTE_PRESENT;
			}
			leaf->entry[first + i] = entry;
		}
		gpu_flush(&leaf->entry[first], n * 8);
		start = stop;
	}
	return true;
}

static uint32_t
gpu_first_binding(const struct gpu_vm *space, uint64_t address)      // the first that ends behind it
{
	uint32_t low = 0, high = space->count;

	while (low < high) {
		uint32_t middle = (low + high) / 2;
		if (space->binding[middle].end <= address) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}
	return low;
}

static bool
gpu_binding_insert(struct gpu_vm *space, uint32_t at, const struct gpu_binding *b)
{
	if (space->count == space->capacity) {
		uint32_t want = space->capacity ? space->capacity * 2 : 64;
		struct gpu_binding *now = (struct gpu_binding *)gpu_grow(space->binding, space->capacity, want, sizeof(*now));
		if (!now) {
			return false;
		}
		space->binding = now;
		space->capacity = want;
	}
	memmove(&space->binding[at + 1], &space->binding[at], (space->count - at) * sizeof(*b));
	space->binding[at] = *b;
	space->count++;
	return true;
}

static bool
gpu_unmap(struct gpu_vm *space, uint64_t start, uint64_t end)
{
	uint32_t at = gpu_first_binding(space, start);

	while (at < space->count && space->binding[at].start < end) {
		struct gpu_binding *b = &space->binding[at];
		if (b->start < start && b->end > end) {                 // a hole in the middle
			struct gpu_binding right = *b;
			right.start = end;
			right.offset += b->object ? end - b->start : 0;
			if (!gpu_binding_insert(space, at + 1, &right)) {
				return false;
			}
			space->binding[at].end = start;
			if (right.object) {
				right.object->refs++;
			}
			break;
		}
		if (b->start < start) {
			b->end = start;
			at++;
		} else if (b->end > end) {
			b->offset += b->object ? end - b->start : 0;
			b->start = end;
			break;
		} else {
			struct gpu_object *o = b->object;
			memmove(b, b + 1, (space->count - at - 1) * sizeof(*b));
			space->count--;
			if (o) {
				gpu_object_retire(o);
			}
		}
	}
	(void)gpu_write_range(space, start, end, NULL);
	return true;
}

static int
gpu_map_range(struct gpu_vm *space, uint64_t start, uint64_t size, struct gpu_object *object, uint64_t offset)
{
	struct gpu_binding b = {start, start + size, offset, object};

	if (!gpu_unmap(space, b.start, b.end) || !gpu_binding_insert(space, gpu_first_binding(space, start), &b)) {
		return ENOMEM;
	}
	if (object) {
		object->refs++;
	}
	if (!gpu_write_range(space, b.start, b.end, &b)) {
		(void)gpu_unmap(space, b.start, b.end);
		return ENOMEM;
	}
	return 0;
}

static struct gpu_vm *
gpu_space_make(void)
{
	struct gpu_vm *s = gpu_scratch_make() ? (struct gpu_vm *)gpu_alloc(sizeof(*s)) : NULL;

	if (s && !(s->top = gpu_node_make(3))) {
		gpu_free(s, sizeof(*s));
		return NULL;
	}
	if (s) {
		s->refs = 1;
	}
	return s;
}

static void
gpu_space_put(struct gpu_vm *s)
{
	if (--s->refs) {
		return;
	}
	for (uint32_t i = 0; i < s->count; i++) {
		if (s->binding[i].object) {
			gpu_object_retire(s->binding[i].object);
		}
	}
	if (s->binding) {
		gpu_free(s->binding, s->capacity * sizeof(s->binding[0]));
	}
	gpu_node_free(s->top);
	gpu_free(s, sizeof(*s));
}

/* ---- queues: a list that waits or runs holds its queue, and the queue its space ---- */

static void
gpu_queue_put(struct gpu_queue *q)
{
	if (--q->refs) {
		return;
	}
	if (q->space) {
		gpu_queue_free(q);
		gpu_space_put(q->space);
	}
	gpu_free(q, sizeof(*q));
}

// For the engine's thread: the next list, or false. Its queue stays until gpu_finish.
static bool
gpu_next(struct gpu_job *job)
{
	if (gpu_taken == gpu_last) {
		return false;
	}
	*job = gpu_jobs[++gpu_taken % GPU_JOBS];
	return true;
}

static void
gpu_finish(struct gpu_job *job, bool hung)
{
	if (hung) {
		job->queue->banned = true;
	}
	gpu_done = job->fence;
	gpu_queue_put(job->queue);
	gpu_wake();
	if (gpu_taken == gpu_last) {
		gpu_collect();
	}
}

/* ---- sync objects ---- */

static void
gpu_sync_settle(struct gpu_sync *s)
{
	uint32_t n = 0;

	while (n < s->count && s->point[n].fence <= gpu_done) {
		s->value = s->point[n++].point;
	}
	if (n) {
		s->count -= n;
		memmove(s->point, s->point + n, s->count * sizeof(s->point[0]));
	}
}

static int
gpu_sync_give(struct gpu_sync *s, uint64_t point, uint64_t fence)
{
	gpu_sync_settle(s);
	s->has = true;
	if (!point) {
		s->fence = fence;
		s->count = 0;
		s->value = 0;
		return 0;
	}
	if (s->count ? point <= s->point[s->count - 1].point : point <= s->value) {
		return 0;               // Linux warns and keeps the order it had
	}
	if (s->count == s->capacity) {
		uint32_t want = s->capacity ? s->capacity * 2 : 8;
		struct gpu_point *now = (struct gpu_point *)gpu_grow(s->point, s->capacity, want, sizeof(*now));
		if (!now) {
			return ENOMEM;
		}
		s->point = now;
		s->capacity = want;
	}
	s->point[s->count].point = point;
	s->point[s->count++].fence = fence;
	return 0;
}

// The fence of a point (0: of all it has). False: nobody has promised it yet.
static bool
gpu_sync_fence(struct gpu_sync *s, uint64_t point, uint64_t *fence)
{
	gpu_sync_settle(s);
	*fence = 0;
	if (!s->has) {
		return false;
	}
	if (!point) {
		*fence = s->count ? s->point[s->count - 1].fence : s->fence;
		return true;
	}
	if (point <= s->value) {
		return true;
	}
	for (uint32_t i = 0; i < s->count; i++) {
		if (s->point[i].fence > *fence) {
			*fence = s->point[i].fence;
		}
		if (s->point[i].point >= point) {
			return true;
		}
	}
	return false;
}

static void
gpu_sync_put(struct gpu_sync *s)
{
	if (--s->refs == 0) {
		if (s->point) {
			gpu_free(s->point, s->capacity * sizeof(s->point[0]));
		}
		gpu_free(s, sizeof(*s));
	}
}

/* ---- handles ---- */

static void *
gpu_find(struct gpu_client *c, uint32_t handle, enum gpu_kind kind)
{
	return handle && handle < c->count && c->slot[handle].kind == kind ? c->slot[handle].it : NULL;
}

static uint32_t
gpu_handle(struct gpu_client *c, void *it, enum gpu_kind kind)
{
	if (c->closed) {
		return 0;
	}
	for (uint32_t at = c->hint ? c->hint : 1;; at++) {
		if (at >= c->count) {
			uint32_t want = c->count ? c->count * 2 : 256;
			struct gpu_slot *now = want <= GPU_HANDLES ? (struct gpu_slot *)gpu_grow(c->slot, c->count, want, sizeof(*now)) : NULL;
			if (!now) {
				return 0;
			}
			c->slot = now;
			c->count = want;
		}
		if (c->slot[at].kind == GPU_NONE) {
			c->slot[at].it = it;
			c->slot[at].kind = kind;
			c->hint = at + 1;
			return at;
		}
	}
}

static int
gpu_close(struct gpu_client *c, uint32_t handle, enum gpu_kind kind)
{
	void *it = gpu_find(c, handle, kind);

	if (!it) {
		return ENOENT;
	}
	c->slot[handle].kind = GPU_NONE;
	c->slot[handle].it = NULL;
	if (handle < c->hint) {
		c->hint = handle;
	}
	switch (kind) {
	case GPU_OBJECT:
		c->held -= ((struct gpu_object *)it)->size;
		gpu_object_retire((struct gpu_object *)it);
		break;
	case GPU_SPACE_OF:
		gpu_space_put((struct gpu_vm *)it);
		break;
	case GPU_QUEUE:
		gpu_queue_put((struct gpu_queue *)it);
		break;
	default:
		gpu_sync_put((struct gpu_sync *)it);
		break;
	}
	return 0;
}

// The program is gone. Takes the lock itself.
static void
gpu_client_end(struct gpu_client *c)
{
	gpu_lock();
	for (int kind = GPU_SYNC; kind > GPU_NONE; kind--) {
		for (uint32_t i = 1; i < c->count; i++) {
			if (c->slot[i].kind == kind) {
				(void)gpu_close(c, i, (enum gpu_kind)kind);
			}
		}
	}
	if (c->slot) {
		gpu_free(c->slot, c->count * sizeof(c->slot[0]));
	}
	c->slot = NULL;
	c->count = c->hint = 0;
	gpu_wake();                             // threads of this program that wait find their handles gone
	gpu_collect();
	gpu_unlock();
}

/* ---- the calls ---- */

static int
gpu_call_query(struct drm_xe_device_query *q)
{
	union {
		uint64_t align[64];
		struct { uint32_t n, pad; struct drm_xe_engine engine[2]; } engines;
		struct { uint32_t n, pad; struct drm_xe_mem_region region[1]; } regions;
		struct { uint32_t n, pad; uint64_t info[5]; } config;
		struct { uint32_t n, pad; struct drm_xe_gt gt[1]; } gts;
		struct { struct { uint16_t gt, type; uint32_t bytes; uint8_t mask[8]; } part[4]; } units;
		struct drm_xe_query_engine_cycles cycles;
	} a;
	struct gpu_facts f;
	uint32_t size;
	int error;

	memset(&a, 0, sizeof(a));
	gpu_facts(&f);
	switch (q->query) {
	case DRM_XE_DEVICE_QUERY_ENGINES:
		size = sizeof(a.engines);
		a.engines.n = 1;
		a.engines.engine[0].instance.engine_class = DRM_XE_ENGINE_CLASS_RENDER;
		if (f.video > 1) {              // listed only on request: Mesa offers its programs one more kind of queue then
			a.engines.n = 2;
			a.engines.engine[1].instance.engine_class = DRM_XE_ENGINE_CLASS_VIDEO_DECODE;
		} else {
			size -= sizeof(a.engines.engine[1]);
		}
		break;
	case DRM_XE_DEVICE_QUERY_MEM_REGIONS:
		size = sizeof(a.regions);
		a.regions.n = 1;
		a.regions.region[0].mem_class = DRM_XE_MEM_REGION_CLASS_SYSMEM;
		a.regions.region[0].min_page_size = 4096;
		a.regions.region[0].total_size = f.memory;
		a.regions.region[0].used = gpu_total < f.memory ? gpu_total : f.memory;
		break;
	case DRM_XE_DEVICE_QUERY_CONFIG:
		size = sizeof(a.config);
		a.config.n = 5;
		a.config.info[DRM_XE_QUERY_CONFIG_REV_AND_DEVICE_ID] = f.device | (uint64_t)f.revision << 16;
		a.config.info[DRM_XE_QUERY_CONFIG_MIN_ALIGNMENT] = 4096;
		a.config.info[DRM_XE_QUERY_CONFIG_VA_BITS] = 48;
		a.config.info[DRM_XE_QUERY_CONFIG_MAX_EXEC_QUEUE_PRIORITY] = 1;         // the usual one
		break;
	case DRM_XE_DEVICE_QUERY_GT_LIST:
		size = sizeof(a.gts);
		a.gts.n = 1;
		a.gts.gt[0].type = DRM_XE_QUERY_GT_TYPE_MAIN;
		a.gts.gt[0].reference_clock = f.clock;
		a.gts.gt[0].near_mem_regions = 1;
		a.gts.gt[0].ip_ver_major = 12;
		break;
	case DRM_XE_DEVICE_QUERY_GT_TOPOLOGY:
		size = sizeof(a.units);
		for (int i = 0; i < 4; i++) {
			static const uint16_t type[] = {DRM_XE_TOPO_DSS_GEOMETRY, DRM_XE_TOPO_DSS_COMPUTE, DRM_XE_TOPO_L3_BANK, DRM_XE_TOPO_EU_PER_DSS};
			uint64_t mask = i < 2 ? f.subslices : i == 2 ? 0xff : f.units;
			a.units.part[i].type = type[i];
			a.units.part[i].bytes = 8;
			memcpy(a.units.part[i].mask, &mask, 8);
		}
		break;
	case DRM_XE_DEVICE_QUERY_HWCONFIG:
		q->size = 0;                    // this chip has no such table
		return 0;
	case DRM_XE_DEVICE_QUERY_ENGINE_CYCLES: {
		size = sizeof(a.cycles);
		if (q->size != size) {
			break;
		}
		if ((error = gpu_in(&a.cycles, q->data, size)) != 0) {
			return error;
		}
		if (a.cycles.eci.engine_class != DRM_XE_ENGINE_CLASS_RENDER) {
			return EINVAL;
		}
		a.cycles.width = 36;
		uint64_t cycles, at, took;
		gpu_cycles(&cycles, &at, &took);
		a.cycles.engine_cycles = cycles;
		a.cycles.cpu_timestamp = at;
		a.cycles.cpu_delta = took;
		break;
	}
	default:
		return EINVAL;
	}
	if (!q->size) {
		q->size = size;
		return 0;
	}
	return q->size != size ? EINVAL : gpu_out(&a, q->data, size);
}

// The program that draws the desktop aborts when it is refused, and every other program goes down with it. So the others stop
// at the limit, and it alone may go this much further.
#define GPU_FOR_SCREEN (1024ull << 20)
static bool
gpu_may_take(uint64_t total, uint64_t size, uint64_t limit, bool screen)
{
	const uint64_t most = limit + (screen ? GPU_FOR_SCREEN : 0);

	return size <= limit && total <= most && size <= most - total;
}

// 24 Dec 2026: the others together had taken all of it and the desktop's share too, within seconds. So of the limit they leave this
// much alone, whatever the desktop holds itself, and one program gets no more than half: it is refused, not the desktop.
static bool
gpu_app_may_take(uint64_t apps, uint64_t held, uint64_t size, uint64_t limit)
{
	return gpu_may_take(apps, size, limit - limit / 6, false) && gpu_may_take(held, size, limit / 2, false);
}

static int
gpu_call_create(struct gpu_client *c, struct drm_xe_gem_create *a)
{
	struct gpu_facts f;
	struct gpu_object *o;

	gpu_facts(&f);
	if (a->extensions) {
		return EINVAL;                  // protected content
	}
	if (!a->size || (a->size & 4095) || a->placement != 1) {
		return EINVAL;
	}
	if (!gpu_may_take(gpu_total, a->size, f.memory, c->screen) ||
	    (!c->screen && !gpu_app_may_take(gpu_total - gpu_screen_total, c->held, a->size, f.memory))) {
		gpu_refused.count++;
		gpu_refused.pid = c->pid;
		gpu_refused.size = a->size;
		gpu_refused.held = c->held;
		return ENOMEM;
	}
	gpu_total += a->size;                   // ours, before the lock goes
	gpu_screen_total += c->screen ? a->size : 0;
	gpu_unlock();
	o = (struct gpu_object *)gpu_alloc(sizeof(*o));
	if (o && !(o->pages = gpu_pages_make(a->size))) {
		gpu_free(o, sizeof(*o));
		o = NULL;
	}
	gpu_lock();
	if (!o) {
		gpu_total -= a->size;
		gpu_screen_total -= c->screen ? a->size : 0;
		return ENOMEM;
	}
	o->refs = 1;
	o->size = a->size;
	o->screen = c->screen;
	a->handle = gpu_handle(c, o, GPU_OBJECT);
	if (!a->handle) {
		gpu_object_put(o);
		return ENOMEM;
	}
	c->held += o->size;
	return 0;
}

enum { GPU_AT_ONCE = 1024 };

// Copies an array in. Free with gpu_free(result, n * each).
static int
gpu_array(void **to, uint64_t from, uint32_t n, size_t each)
{
	int error;

	*to = NULL;
	if (!n) {
		return 0;
	}
	if (n > 65536 || !(*to = gpu_alloc(n * each))) {
		return n > 65536 ? EINVAL : ENOMEM;
	}
	if ((error = gpu_in(*to, from, n * each)) != 0) {
		gpu_free(*to, n * each);
		*to = NULL;
	}
	return error;
}

// What must be finished first. Signals are only checked.
static int
gpu_sync_check(struct gpu_client *c, const struct drm_xe_sync *s, uint32_t n, uint64_t *fence)
{
	*fence = 0;
	for (uint32_t i = 0; i < n; i++) {
		uint64_t point = s[i].type == DRM_XE_SYNC_TYPE_TIMELINE_SYNCOBJ ? s[i].timeline_value : 0, one;
		struct gpu_sync *it = s[i].type <= DRM_XE_SYNC_TYPE_TIMELINE_SYNCOBJ ? (struct gpu_sync *)gpu_find(c, s[i].handle, GPU_SYNC) : NULL;
		if (!it) {
			return ENOENT;
		}
		if (s[i].flags & DRM_XE_SYNC_FLAG_SIGNAL) {
			if (s[i].type == DRM_XE_SYNC_TYPE_TIMELINE_SYNCOBJ && !point) {
				return EINVAL;
			}
			continue;
		}
		if (s[i].type == DRM_XE_SYNC_TYPE_TIMELINE_SYNCOBJ && !point) {
			continue;
		}
		if (!gpu_sync_fence(it, point, &one)) {
			return EINVAL;
		}
		*fence = one > *fence ? one : *fence;
	}
	return 0;
}

static int
gpu_sync_signal(struct gpu_client *c, const struct drm_xe_sync *s, uint32_t n, uint64_t fence)
{
	int error = 0;

	for (uint32_t i = 0; i < n; i++) {
		struct gpu_sync *it = (struct gpu_sync *)gpu_find(c, s[i].handle, GPU_SYNC);
		if (it && (s[i].flags & DRM_XE_SYNC_FLAG_SIGNAL)) {
			int one = gpu_sync_give(it, s[i].type == DRM_XE_SYNC_TYPE_TIMELINE_SYNCOBJ ? s[i].timeline_value : 0, fence);
			error = one ? one : error;
		}
	}
	gpu_wake();
	return error;
}

static int
gpu_wait_done(uint64_t fence)
{
	while (gpu_done < fence) {
		int error = gpu_sleep(INT64_MAX);
		if (error) {
			return error;
		}
	}
	return 0;
}

static int
gpu_bind_one(struct gpu_client *c, struct gpu_vm *space, const struct drm_xe_vm_bind_op *b)
{
	struct gpu_object *o;
	uint64_t end;
	int error;

	if (b->op == DRM_XE_VM_BIND_OP_UNMAP_ALL) {
		o = (struct gpu_object *)gpu_find(c, b->obj, GPU_OBJECT);
		if (!o) {
			return ENOENT;
		}
		for (uint32_t i = 0; i < space->count;) {
			if (space->binding[i].object == o) {
				if (!gpu_unmap(space, space->binding[i].start, space->binding[i].end)) {
					return ENOMEM;
				}
			} else {
				i++;
			}
		}
		return 0;
	}
	if (!b->range || (b->range & 4095) || (b->addr & 4095) || __builtin_add_overflow(b->addr, b->range, &end) || end > 1ull << 48) {
		return EINVAL;
	}
	switch (b->op) {
	case DRM_XE_VM_BIND_OP_UNMAP:
		return gpu_unmap(space, b->addr, end) ? 0 : ENOMEM;
	case DRM_XE_VM_BIND_OP_MAP:
		if (b->flags & DRM_XE_VM_BIND_FLAG_NULL) {
			return gpu_map_range(space, b->addr, b->range, NULL, 0);
		}
		o = (struct gpu_object *)gpu_find(c, b->obj, GPU_OBJECT);
		if (!o) {
			return ENOENT;
		}
		if ((b->obj_offset & 4095) || b->obj_offset > o->size || b->range > o->size - b->obj_offset) {
			return EINVAL;
		}
		return gpu_map_range(space, b->addr, b->range, o, b->obj_offset);
	case DRM_XE_VM_BIND_OP_MAP_USERPTR: {
		if (b->userptr & 4095) {
			return EINVAL;
		}
		void *task = c->task;
		uint64_t uptr = b->userptr, urange = b->range;
		struct gpu_facts f;
		gpu_facts(&f);
		if (!gpu_may_take(gpu_user_total, urange, f.memory, c->screen)) {
			return ENOMEM;          // it is held in memory: as much again as the buffers, no more
		}
		gpu_user_total += urange;       // ours, before the lock goes
		gpu_unlock();
		o = (struct gpu_object *)gpu_alloc(sizeof(*o));
		if (o && !(o->pages = gpu_pages_user(task, uptr, urange))) {
			gpu_free(o, sizeof(*o));
			o = NULL;
		}
		gpu_lock();
		if (!o) {
			gpu_user_total -= urange;
			return EFAULT;
		}
		o->refs = 1;
		o->size = urange;
		o->user = true;
		error = gpu_map_range(space, b->addr, urange, o, 0);
		gpu_object_put(o);              // the binding holds it now
		return error;
	}
	case DRM_XE_VM_BIND_OP_PREFETCH:
		return 0;
	}
	return EINVAL;
}

static int
gpu_call_bind(struct gpu_client *c, const struct drm_xe_vm_bind *a)
{
	struct gpu_vm *space = (struct gpu_vm *)gpu_find(c, a->vm_id, GPU_SPACE_OF);
	struct drm_xe_vm_bind_op *ops = NULL;
	void *syncs = NULL;
	uint64_t fence;
	int error;

	if (!space) {
		return ENOENT;
	}
	if (a->exec_queue_id && !gpu_find(c, a->exec_queue_id, GPU_QUEUE)) {
		return ENOENT;
	}
	if (a->num_syncs > GPU_AT_ONCE) {
		return EINVAL;
	}
	if ((error = gpu_array(&syncs, a->syncs, a->num_syncs, sizeof(struct drm_xe_sync))) != 0) {
		return error;
	}
	if (a->num_binds > 1 && (error = gpu_array((void **)&ops, a->vector_of_binds, a->num_binds, sizeof(*ops))) != 0) {
		goto done;
	}
	space->refs++;                          // waiting lets the lock go
	if ((error = gpu_sync_check(c, (struct drm_xe_sync *)syncs, a->num_syncs, &fence)) == 0) {
		error = gpu_wait_done(fence);
	}
	for (uint32_t i = 0; i < a->num_binds && !error; i++) {
		error = gpu_bind_one(c, space, ops ? &ops[i] : &a->bind);
	}
	if (!error) {
		error = gpu_sync_signal(c, (struct drm_xe_sync *)syncs, a->num_syncs, 0);
	}
	gpu_space_put(space);
done:
	if (ops) {
		gpu_free(ops, a->num_binds * sizeof(*ops));
	}
	if (syncs) {
		gpu_free(syncs, a->num_syncs * sizeof(struct drm_xe_sync));
	}
	return error;
}

static int
gpu_call_queue(struct gpu_client *c, struct drm_xe_exec_queue_create *a)
{
	struct gpu_vm *space = (struct gpu_vm *)gpu_find(c, a->vm_id, GPU_SPACE_OF);
	struct drm_xe_engine_class_instance place;
	struct gpu_queue *q;
	struct gpu_facts f;
	int error;

	gpu_facts(&f);
	if (a->width != 1 || !a->num_placements || (error = gpu_in(&place, a->instances, sizeof(place))) != 0) {
		return EINVAL;
	}
	if (place.gt_id || (place.engine_class != DRM_XE_ENGINE_CLASS_VM_BIND &&
	    ((place.engine_class != DRM_XE_ENGINE_CLASS_RENDER && (place.engine_class != DRM_XE_ENGINE_CLASS_VIDEO_DECODE || !f.video)) ||
	    place.engine_instance))) {
		return EINVAL;
	}
	if (!space) {
		return ENOENT;
	}
	if (!(q = (struct gpu_queue *)gpu_alloc(sizeof(*q)))) {
		return ENOMEM;
	}
	q->refs = 1;
	q->video = place.engine_class == DRM_XE_ENGINE_CLASS_VIDEO_DECODE;
	if (place.engine_class != DRM_XE_ENGINE_CLASS_VM_BIND) {
		if ((error = gpu_queue_make(q, space->top->physical)) != 0) {
			gpu_free(q, sizeof(*q));
			return error;
		}
		q->space = space;
		space->refs++;
	}
	if (!(a->exec_queue_id = gpu_handle(c, q, GPU_QUEUE))) {
		gpu_queue_put(q);
		return ENOMEM;
	}
	return 0;
}

static int
gpu_call_exec(struct gpu_client *c, const struct drm_xe_exec *a)
{
	struct gpu_queue *q = (struct gpu_queue *)gpu_find(c, a->exec_queue_id, GPU_QUEUE);
	void *syncs;
	uint64_t fence;
	int error;

	if (!q || !q->space) {
		return ENOENT;
	}
	if (a->num_batch_buffer > 1 || a->num_syncs > GPU_AT_ONCE || (a->address & 3) || a->address >> 48) {
		return EINVAL;
	}
	if (q->banned) {
		return ECANCELED;
	}
	if ((error = gpu_array(&syncs, a->syncs, a->num_syncs, sizeof(struct drm_xe_sync))) != 0) {
		return error;
	}
	q->refs++;
	while (a->num_batch_buffer && gpu_last - gpu_done >= GPU_JOBS - 1 && !error) {
		error = gpu_sleep(INT64_MAX);
	}
	// Whatever it waits for has a lower number, so the order does the waiting.
	if (!error && (error = gpu_sync_check(c, (struct drm_xe_sync *)syncs, a->num_syncs, &fence)) == 0) {
		if (a->num_batch_buffer) {
			fence = ++gpu_last;
			gpu_jobs[fence % GPU_JOBS].fence = fence;
			gpu_jobs[fence % GPU_JOBS].address = a->address;
			gpu_jobs[fence % GPU_JOBS].queue = q;
			q->refs++;
			q->last = fence;
		} else if (q->last > fence) {
			fence = q->last;
		}
		error = gpu_sync_signal(c, (struct drm_xe_sync *)syncs, a->num_syncs, fence);
	}
	gpu_queue_put(q);
	if (syncs) {
		gpu_free(syncs, a->num_syncs * sizeof(struct drm_xe_sync));
	}
	return error;
}

// Mesa's side (bladedrm.c) turns the time on its clock into nanoseconds from now; INT64_MAX has no end.
static int
gpu_call_wait(struct gpu_client *c, uint64_t handles, uint64_t points, uint32_t n, uint32_t flags, int64_t timeout, uint32_t *first)
{
	uint32_t *handle = NULL;
	uint64_t *point = NULL, end = timeout == INT64_MAX ? UINT64_MAX : gpu_now() + (timeout > 0 ? (uint64_t)timeout : 0);
	int error = n ? gpu_array((void **)&handle, handles, n, sizeof(*handle)) : EINVAL;

	if (!error && points) {
		error = gpu_array((void **)&point, points, n, sizeof(*point));
	}
	while (!error) {
		uint32_t ready = 0;
		for (uint32_t i = n; i-- > 0 && !error;) {
			struct gpu_sync *s = (struct gpu_sync *)gpu_find(c, handle[i], GPU_SYNC);
			uint64_t fence;
			if (!s) {
				error = ENOENT;
			} else if (!gpu_sync_fence(s, point ? point[i] : 0, &fence)) {
				error = flags & (DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT | DRM_SYNCOBJ_WAIT_FLAGS_WAIT_AVAILABLE) ? 0 : EINVAL;
			} else if (fence <= gpu_done || (flags & DRM_SYNCOBJ_WAIT_FLAGS_WAIT_AVAILABLE)) {
				ready++;
				*first = i;
			}
		}
		if (error || ready == n || (ready && !(flags & DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL))) {
			break;
		}
		uint64_t now = gpu_now();
		error = end <= now ? ETIME : gpu_sleep(end == UINT64_MAX ? INT64_MAX : (int64_t)(end - now));
		if (error == ETIME && gpu_now() < end) {
			error = 0;
		}
	}
	if (point) {
		gpu_free(point, n * sizeof(*point));
	}
	if (handle) {
		gpu_free(handle, n * sizeof(*handle));
	}
	return error;
}

enum gpu_many { GPU_RESET, GPU_SIGNAL, GPU_POINTS, GPU_QUERY };

static int
gpu_call_many(struct gpu_client *c, uint64_t handles, uint64_t points, uint32_t n, uint32_t flags, enum gpu_many what)
{
	uint32_t *handle = NULL;
	uint64_t *point = NULL;
	int error = n ? gpu_array((void **)&handle, handles, n, sizeof(*handle)) : EINVAL;

	if (!error && what >= GPU_POINTS) {
		error = gpu_array((void **)&point, points, n, sizeof(*point));
	}
	for (uint32_t i = 0; i < n && !error; i++) {
		error = gpu_find(c, handle[i], GPU_SYNC) ? 0 : ENOENT;
	}
	for (uint32_t i = 0; i < n && !error; i++) {
		struct gpu_sync *s = (struct gpu_sync *)gpu_find(c, handle[i], GPU_SYNC);
		if (what == GPU_RESET) {
			s->has = false;
			s->count = 0;
			s->value = s->fence = 0;
		} else if (what == GPU_QUERY) {
			gpu_sync_settle(s);
			point[i] = (flags & DRM_SYNCOBJ_QUERY_FLAGS_LAST_SUBMITTED) && s->count ? s->point[s->count - 1].point : s->value;
		} else {
			error = gpu_sync_give(s, point ? point[i] : 0, 0);
		}
	}
	if (!error && what == GPU_QUERY) {
		error = gpu_out(point, points, n * sizeof(*point));
	}
	if (point) {
		gpu_free(point, n * sizeof(*point));
	}
	if (handle) {
		gpu_free(handle, n * sizeof(*handle));
	}
	gpu_wake();
	return error;
}

static int
gpu_call_transfer(struct gpu_client *c, const struct drm_syncobj_transfer *a)
{
	struct gpu_sync *from = (struct gpu_sync *)gpu_find(c, a->src_handle, GPU_SYNC), *to = (struct gpu_sync *)gpu_find(c, a->dst_handle, GPU_SYNC);
	uint64_t fence;

	if (!from || !to) {
		return ENOENT;
	}
	if (!gpu_sync_fence(from, a->src_point, &fence)) {
		return EINVAL;
	}
	int error = gpu_sync_give(to, a->dst_point, fence);
	gpu_wake();
	return error;
}

// One call: its number (the low byte of Linux' request) and the caller's structure. 0 or an errno; ENOTTY for an unknown one.
static int
gpu_call(struct gpu_client *c, uint32_t number, uint64_t user)
{
	union {
		struct drm_xe_device_query query;
		struct drm_xe_gem_create create;
		struct drm_xe_gem_mmap_offset offset;
		struct drm_xe_vm_create space;
		struct drm_xe_vm_destroy space_end;
		struct drm_xe_vm_bind bind;
		struct drm_xe_vm_get_property fault;
		struct drm_xe_exec_queue_create queue;
		struct drm_xe_exec_queue_destroy queue_end;
		struct drm_xe_exec_queue_get_property state;
		struct drm_xe_exec exec;
		struct drm_gem_close close;
		struct drm_get_cap cap;
		struct drm_syncobj_create sync;
		struct drm_syncobj_destroy sync_end;
		struct drm_syncobj_wait wait;
		struct drm_syncobj_timeline_wait points;
		struct drm_syncobj_array array;
		struct drm_syncobj_timeline_array many;
		struct drm_syncobj_transfer transfer;
	} a;
#define NR(request) ((request) & 0xff)
	static const struct { uint8_t number, size; bool back; } table[] = {
		{NR(DRM_IOCTL_XE_DEVICE_QUERY), sizeof(a.query), true}, {NR(DRM_IOCTL_XE_GEM_CREATE), sizeof(a.create), true},
		{NR(DRM_IOCTL_XE_GEM_MMAP_OFFSET), sizeof(a.offset), true}, {NR(DRM_IOCTL_XE_VM_CREATE), sizeof(a.space), true},
		{NR(DRM_IOCTL_XE_VM_DESTROY), sizeof(a.space_end), false}, {NR(DRM_IOCTL_XE_VM_BIND), sizeof(a.bind), false},
		{NR(DRM_IOCTL_XE_VM_GET_PROPERTY), sizeof(a.fault), true}, {NR(DRM_IOCTL_XE_EXEC_QUEUE_CREATE), sizeof(a.queue), true},
		{NR(DRM_IOCTL_XE_EXEC_QUEUE_DESTROY), sizeof(a.queue_end), false},
		{NR(DRM_IOCTL_XE_EXEC_QUEUE_GET_PROPERTY), sizeof(a.state), true}, {NR(DRM_IOCTL_XE_EXEC), sizeof(a.exec), false},
		{NR(DRM_IOCTL_GEM_CLOSE), sizeof(a.close), false}, {NR(DRM_IOCTL_GET_CAP), sizeof(a.cap), true},
		{NR(DRM_IOCTL_SYNCOBJ_CREATE), sizeof(a.sync), true}, {NR(DRM_IOCTL_SYNCOBJ_DESTROY), sizeof(a.sync_end), false},
		{NR(DRM_IOCTL_SYNCOBJ_WAIT), sizeof(a.wait), true}, {NR(DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT), sizeof(a.points), true},
		{NR(DRM_IOCTL_SYNCOBJ_RESET), sizeof(a.array), false}, {NR(DRM_IOCTL_SYNCOBJ_SIGNAL), sizeof(a.array), false},
		{NR(DRM_IOCTL_SYNCOBJ_TIMELINE_SIGNAL), sizeof(a.many), false}, {NR(DRM_IOCTL_SYNCOBJ_QUERY), sizeof(a.many), true},
		{NR(DRM_IOCTL_SYNCOBJ_TRANSFER), sizeof(a.transfer), false},
	};
	uint32_t at = 0;
	int error;
	void *it;

	while (at < sizeof(table) / sizeof(table[0]) && table[at].number != number) {
		at++;
	}
	if (at == sizeof(table) / sizeof(table[0])) {
		return ENOTTY;
	}
	memset(&a, 0, sizeof(a));
	if ((error = gpu_in(&a, user, table[at].size)) != 0) {
		return error;
	}
	gpu_lock();
	gpu_collect();
	switch (number) {
	case NR(DRM_IOCTL_XE_DEVICE_QUERY):
		error = gpu_call_query(&a.query);
		break;
	case NR(DRM_IOCTL_XE_GEM_CREATE):
		error = gpu_call_create(c, &a.create);
		break;
	case NR(DRM_IOCTL_XE_GEM_MMAP_OFFSET):
		a.offset.offset = (uint64_t)a.offset.handle << 12;
		error = gpu_find(c, a.offset.handle, GPU_OBJECT) ? 0 : ENOENT;
		break;
	case NR(DRM_IOCTL_XE_VM_CREATE):
		if (a.space.flags & ~DRM_XE_VM_CREATE_FLAG_SCRATCH_PAGE) {
			error = EINVAL;         // page faults, which this chip cannot do
		} else if (!(it = gpu_space_make())) {
			error = ENOMEM;
		} else if (!(a.space.vm_id = gpu_handle(c, it, GPU_SPACE_OF))) {
			gpu_space_put((struct gpu_vm *)it);
			error = ENOMEM;
		}
		break;
	case NR(DRM_IOCTL_XE_VM_DESTROY):
		error = gpu_close(c, a.space_end.vm_id, GPU_SPACE_OF);
		break;
	case NR(DRM_IOCTL_XE_VM_BIND):
		error = gpu_call_bind(c, &a.bind);
		break;
	case NR(DRM_IOCTL_XE_VM_GET_PROPERTY):
		a.fault.size = 0;
		error = gpu_find(c, a.fault.vm_id, GPU_SPACE_OF) ? 0 : ENOENT;
		break;
	case NR(DRM_IOCTL_XE_EXEC_QUEUE_CREATE):
		error = gpu_call_queue(c, &a.queue);
		break;
	case NR(DRM_IOCTL_XE_EXEC_QUEUE_DESTROY):
		error = gpu_close(c, a.queue_end.exec_queue_id, GPU_QUEUE);
		break;
	case NR(DRM_IOCTL_XE_EXEC_QUEUE_GET_PROPERTY):
		it = gpu_find(c, a.state.exec_queue_id, GPU_QUEUE);
		if (!it || a.state.property != DRM_XE_EXEC_QUEUE_GET_PROPERTY_BAN) {
			error = it ? EINVAL : ENOENT;
		} else {
			a.state.value = ((struct gpu_queue *)it)->banned;
		}
		break;
	case NR(DRM_IOCTL_XE_EXEC):
		error = gpu_call_exec(c, &a.exec);
		break;
	case NR(DRM_IOCTL_GEM_CLOSE):
		error = gpu_close(c, a.close.handle, GPU_OBJECT);
		break;
	case NR(DRM_IOCTL_GET_CAP):
		a.cap.value = a.cap.capability == DRM_CAP_SYNCOBJ || a.cap.capability == DRM_CAP_SYNCOBJ_TIMELINE ||
		    a.cap.capability == DRM_CAP_TIMESTAMP_MONOTONIC;
		break;
	case NR(DRM_IOCTL_SYNCOBJ_CREATE):
		if (!(it = gpu_alloc(sizeof(struct gpu_sync)))) {
			error = ENOMEM;
			break;
		}
		((struct gpu_sync *)it)->refs = 1;
		((struct gpu_sync *)it)->has = a.sync.flags & DRM_SYNCOBJ_CREATE_SIGNALED;
		if (!(a.sync.handle = gpu_handle(c, it, GPU_SYNC))) {
			gpu_sync_put((struct gpu_sync *)it);
			error = ENOMEM;
		}
		break;
	case NR(DRM_IOCTL_SYNCOBJ_DESTROY):
		error = gpu_close(c, a.sync_end.handle, GPU_SYNC);
		gpu_wake();
		break;
	case NR(DRM_IOCTL_SYNCOBJ_WAIT):
		error = gpu_call_wait(c, a.wait.handles, 0, a.wait.count_handles, a.wait.flags, a.wait.timeout_nsec, &a.wait.first_signaled);
		break;
	case NR(DRM_IOCTL_SYNCOBJ_TIMELINE_WAIT):
		error = gpu_call_wait(c, a.points.handles, a.points.points, a.points.count_handles, a.points.flags, a.points.timeout_nsec,
		    &a.points.first_signaled);
		break;
	case NR(DRM_IOCTL_SYNCOBJ_RESET):
		error = gpu_call_many(c, a.array.handles, 0, a.array.count_handles, 0, GPU_RESET);
		break;
	case NR(DRM_IOCTL_SYNCOBJ_SIGNAL):
		error = gpu_call_many(c, a.array.handles, 0, a.array.count_handles, 0, GPU_SIGNAL);
		break;
	case NR(DRM_IOCTL_SYNCOBJ_TIMELINE_SIGNAL):
		error = gpu_call_many(c, a.many.handles, a.many.points, a.many.count_handles, a.many.flags, GPU_POINTS);
		break;
	case NR(DRM_IOCTL_SYNCOBJ_QUERY):
		error = gpu_call_many(c, a.many.handles, a.many.points, a.many.count_handles, a.many.flags, GPU_QUERY);
		break;
	case NR(DRM_IOCTL_SYNCOBJ_TRANSFER):
		error = gpu_call_transfer(c, &a.transfer);
		break;
	}
	gpu_unlock();
	if (!error && table[at].back) {
		error = gpu_out(&a, user, table[at].size);
	}
	return error;
#undef NR
}

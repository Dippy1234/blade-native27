/*
 * Reading ahead at the start. A start needs some thousand pieces of about a thousand files, and each program waits for each piece by itself:
 * one reader gets 436 MB/s out of this SSD, sixteen get 3000 (2026-12-27). So the kernel notes once what a start reads through the pager
 * (until 40 s after the Dock is there, at most 5 minutes), keeps the list in /System/Volumes/Preboot/blade-ahead (root only), and at every
 * later start of the same kernel fetches those pieces into the file cache with eight threads, in the same order, from launchd's start on.
 * boot-arg blade-ahead=0: neither; =2: learn again. Diagnose Mode: neither.
 */
#include <libkern/crc.h>
#include <sys/ubc.h>
#include "ahead.h"
#define BLADE_AHEAD_FILE "/System/Volumes/Preboot/blade-ahead"
#define BLADE_AHEAD_NOTES 98304
#define BLADE_AHEAD_THREADS 8
#define BLADE_AHEAD_FREE (3U << 30 >> 12)               /* pages: with less free memory than 3 GB nothing more is fetched */

/* ---- learning */
struct blade_ahead_note { uint32_t file, page, pages; };
static struct blade_ahead_note *blade_ahead_notes;
static struct blade_ahead_seen { vnode_t vp; uint32_t vid; } blade_ahead_seen[BLADE_AHEAD_FILES * 2];   /* open addressing, never more than half full */
static uint32_t blade_ahead_seens, blade_ahead_count;
static bool blade_ahead_learns;
static LCK_GRP_DECLARE(blade_ahead_group, "blade-ahead");
static LCK_SPIN_DECLARE(blade_ahead_lock, &blade_ahead_group);

static uint32_t
blade_ahead_place(vnode_t vp)
{
	return (uint32_t)(((uintptr_t)vp >> 6) * 0x9e3779b1U) % (BLADE_AHEAD_FILES * 2);
}

/* From vnode_pagein, which holds the file: a read from the disk that some program waits for. */
void blade_ahead_pagein(vnode_t vp, memory_object_offset_t start, memory_object_offset_t size);
void
blade_ahead_pagein(vnode_t vp, memory_object_offset_t start, memory_object_offset_t size)
{
	if (__probable(!os_atomic_load(&blade_ahead_learns, acquire)) || size == 0 || start >> 12 > UINT32_MAX || !vnode_isreg(vp) || vnode_isswap(vp)) {
		return;
	}
	const int policy = throttle_get_thread_effective_io_policy();
	if (policy == IOPOL_THROTTLE || policy == IOPOL_UTILITY) {
		return;                                 /* work in the background: nobody waits for it */
	}
	const uint32_t vid = vnode_vid(vp);
	uint32_t at = blade_ahead_place(vp);
	bool known = false;

	lck_spin_lock(&blade_ahead_lock);
	for (uint32_t i = 0; blade_ahead_learns && i < BLADE_AHEAD_FILES * 2; i++, at = (at + 1) % (BLADE_AHEAD_FILES * 2)) {
		if (blade_ahead_seen[at].vp == vp && blade_ahead_seen[at].vid == vid) {
			known = true;
			break;
		}
		if (blade_ahead_seen[at].vp == NULL) {
			if (blade_ahead_seens < BLADE_AHEAD_FILES) {
				blade_ahead_seens++;
				vnode_hold(vp);         /* its memory stays a vnode until the list is written */
				blade_ahead_seen[at].vp = vp;
				blade_ahead_seen[at].vid = vid;
				known = true;
			}
			break;
		}
	}
	if (known && blade_ahead_count < BLADE_AHEAD_NOTES) {
		blade_ahead_notes[blade_ahead_count++] = (struct blade_ahead_note){ at, (uint32_t)(start >> 12), (uint32_t)((size + 0xfff) >> 12) };
	}
	lck_spin_unlock(&blade_ahead_lock);
}

static int
blade_ahead_write(vnode_t file, const void *from, size_t size, off_t at)
{
	int error = 0;

	for (size_t done = 0; done < size && error == 0;) {
		const int part = (int)MIN(size - done, 1U << 20);
		int left = 0;
		error = vn_rdwr(UIO_WRITE, file, (caddr_t)(uintptr_t)from + done, part, at + (off_t)done, UIO_SYSSPACE, IO_NOAUTH,
		    vfs_context_ucred(vfs_context_kernel()), &left, vfs_context_proc(vfs_context_kernel()));
		error = error ? error : left ? EIO : 0;
		done += (size_t)part;
	}
	return error;
}

static void
blade_ahead_save(void)
{
	const size_t most = sizeof(struct blade_ahead_head) + BLADE_AHEAD_RUNS * sizeof(struct blade_ahead_run) + BLADE_AHEAD_NAMES;
	const size_t numbers_size = BLADE_AHEAD_FILES * 2 * sizeof(uint32_t);
	vfs_context_t ctx = vfs_context_kernel();
	struct blade_ahead_head *head = kalloc_data(most, Z_WAITOK | Z_ZERO);
	uint32_t *number = kalloc_data(numbers_size, Z_WAITOK);
	char *names = kalloc_data(BLADE_AHEAD_NAMES, Z_WAITOK | Z_ZERO), path[MAXPATHLEN];
	vnode_t file = NULLVP;
	uint64_t pages = 0;
	uint32_t used = 0, files = 0, runs = 0;
	int error = ENOMEM;

	for (uint32_t i = 0; i < BLADE_AHEAD_FILES * 2; i++) {
		vnode_t vp = blade_ahead_seen[i].vp;
		int size = sizeof(path);
		if (number) {
			number[i] = UINT32_MAX;
		}
		if (vp == NULLVP) {
			continue;
		}
		if (vnode_getwithvid(vp, blade_ahead_seen[i].vid) == 0) {
			if (number && names && vn_getpath(vp, path, &size) == 0 && size > 1 && !blade_ahead_private(path) &&
			    used + (uint32_t)size <= BLADE_AHEAD_NAMES) {
				memcpy(names + used, path, (size_t)size);       /* with its zero */
				used += (uint32_t)size;
				number[i] = files++;
			}
			vnode_put(vp);
		}
		vnode_drop(vp);
	}
	if (head == NULL || number == NULL || names == NULL) {
		goto out;
	}
	struct blade_ahead_run *run = (struct blade_ahead_run *)(head + 1);
	for (uint32_t i = 0; i < blade_ahead_count && runs < BLADE_AHEAD_RUNS; i++) {
		const struct blade_ahead_note *n = &blade_ahead_notes[i];
		if (number[n->file] != UINT32_MAX) {
			runs = blade_ahead_add(run, runs, BLADE_AHEAD_RUNS, number[n->file], n->page, n->pages);
		}
	}
	for (uint32_t i = 0; i < runs; i++) {
		if (pages + run[i].pages > BLADE_AHEAD_MOST) {
			runs = i;                       /* the first reads count: the list is in their order */
			break;
		}
		pages += run[i].pages;
	}
	memcpy(run + runs, names, used);
	const size_t body = runs * sizeof(*run) + used;
	head->files = files;
	head->runs = runs;
	head->names = used;
	head->sum = crc32(0, run, body);
	strlcpy(head->kernel, kernel_uuid_string, sizeof(head->kernel));
	error = vnode_open(BLADE_AHEAD_FILE, O_CREAT | O_TRUNC | FWRITE | O_NOFOLLOW, 0600, 0, &file, ctx);
	if (error == 0) {
		if ((error = vnode_setsize(file, 0, 0, ctx)) == 0 && (error = blade_ahead_write(file, head, sizeof(*head) + body, 0)) == 0 &&
		    (error = VNOP_FSYNC(file, MNT_WAIT, ctx)) == 0) {
			error = blade_ahead_write(file, "BLAHEAD1", 8, 0);
		}
		vnode_close(file, FWRITE, ctx);
	}
out:
	printf("blade-ahead: learnt %u files, %u pieces, %llu MB from %u reads (error %d)\n", files, runs, pages / 256, blade_ahead_count, error);
	kfree_data(head, most);
	kfree_data(number, numbers_size);
	kfree_data(names, BLADE_AHEAD_NAMES);
}

static void
blade_ahead_nap(uint32_t ms)
{
	static int never;
	(void)tsleep(&never, PWAIT, "bladeahead", MAX(1, (int)(ms * (uint32_t)hz / 1000)));
}

extern char *proc_name_address(void *p);
static int
blade_ahead_is_dock(proc_t p, void *found)
{
	if (strcmp(proc_name_address(p), "Dock") == 0) {
		*(bool *)found = true;
		return PROC_RETURNED_DONE;
	}
	return PROC_RETURNED;
}
static bool
blade_ahead_dock(void)
{
	bool found = false;
	proc_iterate(PROC_ALLPROCLIST, blade_ahead_is_dock, &found, NULL, NULL);
	return found;
}

/* ---- fetching */
/* state 0: not tried, 1: being looked up, 2: found (kept from being freed, but in use only during a read: an unmount need not wait), 3: not there yet */
struct blade_ahead_file { vnode_t vp; uint32_t vid, state; };
static struct {
	const struct blade_ahead_run *run;
	const char *name[BLADE_AHEAD_FILES];
	struct blade_ahead_file file[BLADE_AHEAD_FILES];
	uint32_t runs, next, left, missing;
	uint64_t pages;
	bool last;                                              /* the last round: what is not there now is given up */
} blade_ahead;

static void
blade_ahead_fetcher(__unused void *parameter, __unused wait_result_t result)
{
	vfs_context_t ctx = vfs_context_kernel();
	char *part = kalloc_data(BLADE_AHEAD_LONGEST << 12, Z_WAITOK);
	uint32_t i;

	while (part != NULL && (i = os_atomic_inc_orig(&blade_ahead.next, relaxed)) < blade_ahead.runs) {
		const struct blade_ahead_run *r = &blade_ahead.run[i];
		struct blade_ahead_file *f = &blade_ahead.file[r->file];
		int left = 0;
		if (vm_page_free_count < BLADE_AHEAD_FREE) {
			break;
		}
		uint32_t state = os_atomic_load(&f->state, acquire);
		if (state == 0 && os_atomic_cmpxchgv(&f->state, 0, 1, &state, acquire)) {
			vnode_t vp = NULLVP;
			const bool there = vnode_lookup(blade_ahead.name[r->file], VNODE_LOOKUP_NOFOLLOW, &vp, ctx) == 0;
			if (there && !vnode_isreg(vp)) {
				vnode_put(vp);
				state = 3;
			} else if (there) {
				vnode_hold(vp);
				f->vp = vp;
				f->vid = vnode_vid(vp);
				vnode_put(vp);
				state = 2;
			} else {
				state = 3;
			}
			os_atomic_store(&f->state, state, release);
		}
		for (int tries = 0; state == 1 && tries < 200; tries++) {
			blade_ahead_nap(10);
			state = os_atomic_load(&f->state, acquire);
		}
		if (state != 2) {
			os_atomic_inc(&blade_ahead.missing, relaxed);
			continue;
		}
		if (vnode_getwithvid(f->vp, f->vid) != 0) {
			continue;                               /* gone since: macOS reads it itself */
		}
		/* past the file's end it reads less, or nothing: no matter */
		if (vn_rdwr(UIO_READ, f->vp, part, (int)(r->pages << 12), (off_t)r->page << 12, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), &left,
		    vfs_context_proc(ctx)) == 0) {
			os_atomic_add(&blade_ahead.pages, r->pages - ((uint32_t)left >> 12), relaxed);
		}
		vnode_put(f->vp);
	}
	kfree_data(part, BLADE_AHEAD_LONGEST << 12);
	if (os_atomic_dec(&blade_ahead.left, release) == 0) {
		thread_wakeup(&blade_ahead);
	}
	thread_terminate(current_thread());
}

static uint64_t
blade_ahead_ms(void)
{
	uint64_t ns;
	absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
	return ns / NSEC_PER_MSEC;
}

/* One round over all pieces. */
static void
blade_ahead_round(void)
{
	thread_t thread;

	blade_ahead.next = blade_ahead.missing = 0;
	os_atomic_store(&blade_ahead.left, 1, relaxed);         /* this thread's own part */
	for (int i = 0; i < BLADE_AHEAD_THREADS; i++) {
		os_atomic_inc(&blade_ahead.left, relaxed);
		if (kernel_thread_start(blade_ahead_fetcher, NULL, &thread) == KERN_SUCCESS) {
			thread_deallocate(thread);
		} else {
			os_atomic_dec(&blade_ahead.left, relaxed);
		}
	}
	os_atomic_dec(&blade_ahead.left, release);
	while (os_atomic_load(&blade_ahead.left, acquire) != 0) {
		blade_ahead_nap(20);
	}
}

/* False: there is no list that fits. Lets go of vp, the list, once it is read. */
static bool
blade_ahead_fetch(vnode_t vp)
{
	vfs_context_t ctx = vfs_context_kernel();
	const size_t most = sizeof(struct blade_ahead_head) + BLADE_AHEAD_RUNS * sizeof(struct blade_ahead_run) + BLADE_AHEAD_NAMES;
	const uint64_t begin = blade_ahead_ms();
	struct blade_ahead_head *head = kalloc_data(most, Z_WAITOK);
	off_t size = 0;
	int left = 0;
	bool good = false;

	const bool whole = head && vnode_isreg(vp) && vnode_size(vp, &size, ctx) == 0 && size > 0 && (size_t)size <= most &&
	    vn_rdwr(UIO_READ, vp, (caddr_t)head, (int)size, 0, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), &left, vfs_context_proc(ctx)) == 0 &&
	    left == 0;
	vnode_put(vp);
	if (whole && blade_ahead_good(head, (uint64_t)size, kernel_uuid_string, crc32, blade_ahead.name)) {
		good = true;
		blade_ahead.run = (const struct blade_ahead_run *)(head + 1);
		blade_ahead.runs = head->runs;
		blade_ahead_round();
		printf("blade-ahead: %llu MB of %u files read in %llu ms, %u of %u pieces not there yet, %u MB free\n", blade_ahead.pages / 256,
		    head->files, blade_ahead_ms() - begin, blade_ahead.missing, head->runs, vm_page_free_count / 256);
		/* The Data volume comes some seconds later: only the files that were not there. */
		for (int again = 0; again < 60 && blade_ahead.missing != 0 && vm_page_free_count >= BLADE_AHEAD_FREE; again++) {
			vnode_t data = NULLVP;
			blade_ahead_nap(250);
			if (vnode_lookup("/System/Volumes/Data/private/var/db", 0, &data, ctx) != 0) {
				continue;
			}
			vnode_put(data);
			/* the pieces of files that were there are done: leave only the others */
			struct blade_ahead_run *all = (struct blade_ahead_run *)(head + 1);
			uint32_t rest = 0;
			for (uint32_t i = 0; i < blade_ahead.runs; i++) {
				if (blade_ahead.file[all[i].file].state != 2) {
					all[rest++] = all[i];
				}
			}
			for (uint32_t i = 0; i < head->files; i++) {
				if (blade_ahead.file[i].state == 3) {
					blade_ahead.file[i].state = 0;
				}
			}
			blade_ahead.runs = rest;
			const uint64_t before = blade_ahead.pages, now = blade_ahead_ms();
			blade_ahead_round();
			printf("blade-ahead: %llu MB more from the Data volume in %llu ms, %u pieces given up\n", (blade_ahead.pages - before) / 256,
			    blade_ahead_ms() - now, blade_ahead.missing);
			break;
		}
		for (uint32_t i = 0; i < head->files; i++) {
			if (blade_ahead.file[i].state == 2) {
				vnode_drop(blade_ahead.file[i].vp);
			}
		}
	}
	kfree_data(head, most);
	return good;
}

/* After this no page-in touches the notes any more. */
static void
blade_ahead_stop(void)
{
	lck_spin_lock(&blade_ahead_lock);
	blade_ahead_learns = false;
	lck_spin_unlock(&blade_ahead_lock);
}

static void
blade_ahead_thread(void *parameter, __unused wait_result_t result)
{
	const bool learn = parameter != NULL;
	vnode_t vp = NULLVP;
	int error = ENOENT;

	/* launchd mounts Preboot as its first step */
	for (int i = 0; i < 500 && (error = vnode_lookup("/System/Volumes/Preboot/Cryptexes", 0, &vp, vfs_context_kernel())) != 0; i++) {
		blade_ahead_nap(10);
	}
	if (error == 0) {
		vnode_put(vp);
		vp = NULLVP;
		if (!learn && vnode_lookup(BLADE_AHEAD_FILE, VNODE_LOOKUP_NOFOLLOW, &vp, vfs_context_kernel()) == 0) {
			if (blade_ahead_fetch(vp)) {
				blade_ahead_stop();
				for (uint32_t i = 0; i < BLADE_AHEAD_FILES * 2; i++) {
					if (blade_ahead_seen[i].vp != NULLVP) {
						vnode_drop(blade_ahead_seen[i].vp);
						blade_ahead_seen[i].vp = NULLVP;
					}
				}
				goto out;
			}
		}
	}
	/* No list for this kernel: blade_ahead_start has begun taking notes already. */
	for (uint32_t dock = 0, i = 0; i < 300 && dock < 40; i++) {
		blade_ahead_nap(1000);
		dock += dock || blade_ahead_dock();
	}
	blade_ahead_stop();
	blade_ahead_save();
out:
	kfree_data(blade_ahead_notes, BLADE_AHEAD_NOTES * sizeof(struct blade_ahead_note));
	thread_terminate(current_thread());
}

/* When the root volume is there and launchd is about to start. */
void blade_ahead_start(void);
void
blade_ahead_start(void)
{
	static uint32_t once;
	uint32_t wanted = 1;
	char word[8];
	thread_t thread;

	if (__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
		return;
	}
	PE_parse_boot_argn("blade-ahead", &wanted, sizeof(wanted));
	if (wanted == 0 || PE_parse_boot_argn("-v", word, sizeof(word))) {
		return;
	}
	blade_ahead_notes = kalloc_data(BLADE_AHEAD_NOTES * sizeof(struct blade_ahead_note), Z_WAITOK);
	os_atomic_store(&blade_ahead_learns, blade_ahead_notes != NULL, release);
	if (kernel_thread_start(blade_ahead_thread, wanted == 2 ? &blade_ahead_notes : NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	} else {
		blade_ahead_learns = false;
	}
}

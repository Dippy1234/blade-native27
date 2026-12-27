/*
 * The list for the read-ahead at the start (ahead.inc): which parts of which files one start read from the disk, in that order.
 * Only this file's functions look inside it; tests/test_ahead.py runs them as a program. The list is a hint and nothing more:
 * whatever it says, only whole existing files are read into the file cache, and every page is still checked by its user as always.
 */
#define BLADE_AHEAD_FILES 4096
#define BLADE_AHEAD_RUNS 65536
#define BLADE_AHEAD_NAMES (512 * 1024)
#define BLADE_AHEAD_LONGEST 256                         /* pages in one piece: 1 MB */
#define BLADE_AHEAD_MOST (3ULL << 30 >> 12)             /* pages in all: 3 GB */

struct blade_ahead_run { uint32_t file, page, pages; };
struct blade_ahead_head {
	char magic[8];                                  /* written last: without it the file does not count */
	uint32_t files, runs, names, sum;               /* sum: crc32 of what follows the head */
	char kernel[40];                                /* another kernel or translator reads other files: learn again */
};
_Static_assert(sizeof(struct blade_ahead_run) == 12 && sizeof(struct blade_ahead_head) == 64, "the file's layout");

/* Adds one read to the list; joined with one of the last pieces of the same file where they touch or overlap. Returns the new number of pieces. */
static uint32_t
blade_ahead_add(struct blade_ahead_run *run, uint32_t n, uint32_t most, uint32_t file, uint32_t page, uint32_t pages)
{
	if (pages == 0 || page + pages < page) {
		return n;
	}
	for (uint32_t back = 0; back < 48 && back < n; back++) {
		struct blade_ahead_run *r = &run[n - 1 - back];
		const uint32_t end = page + pages, r_end = r->page + r->pages;
		if (r->file != file || page > r_end || end < r->page) {
			continue;
		}
		const uint32_t from = page < r->page ? page : r->page, to = end > r_end ? end : r_end;
		if (to - from <= BLADE_AHEAD_LONGEST) {
			r->page = from;
			r->pages = to - from;
			return n;
		}
	}
	while (pages && n < most) {
		const uint32_t part = pages < BLADE_AHEAD_LONGEST ? pages : BLADE_AHEAD_LONGEST;
		run[n++] = (struct blade_ahead_run){ file, page, part };
		page += part;
		pages -= part;
	}
	return n;
}

/* A file nobody needs to have read ahead, or whose name is nobody's business: people's own files, other disks, swap. */
static bool
blade_ahead_private(const char *path)
{
	static const char *const no[] = { "/Users/", "/System/Volumes/Data/Users/", "/Volumes/", "/private/var/vm/", "/System/Volumes/VM/",
	    "/private/var/folders/", "/System/Volumes/Data/private/var/folders/" };

	for (uint32_t i = 0; i < sizeof(no) / sizeof(no[0]); i++) {
		if (strncmp(path, no[i], strlen(no[i])) == 0) {
			return true;
		}
	}
	return path[0] != '/';
}

/* Is all of it there and in bounds? Then name[] gets the start of each file's name. */
static bool
blade_ahead_good(const struct blade_ahead_head *head, uint64_t size, const char *kernel, uint32_t (*sum)(uint32_t, const void *, size_t),
    const char **name)
{
	if (size < sizeof(*head) || memcmp(head->magic, "BLAHEAD1", 8) != 0 || head->files > BLADE_AHEAD_FILES || head->runs > BLADE_AHEAD_RUNS ||
	    head->names > BLADE_AHEAD_NAMES || strnlen(head->kernel, sizeof(head->kernel)) == sizeof(head->kernel) || strcmp(head->kernel, kernel) != 0 ||
	    size != sizeof(*head) + head->runs * sizeof(struct blade_ahead_run) + head->names ||
	    sum(0, head + 1, (size_t)size - sizeof(*head)) != head->sum) {
		return false;
	}
	const struct blade_ahead_run *run = (const struct blade_ahead_run *)(head + 1);
	const char *at = (const char *)(run + head->runs), *end = at + head->names;
	for (uint32_t i = 0; i < head->files; i++) {
		const size_t n = strnlen(at, (size_t)(end - at));
		if (at + n >= end || blade_ahead_private(at)) {
			return false;
		}
		name[i] = at;
		at += n + 1;
	}
	for (uint32_t i = 0; i < head->runs; i++) {
		if (run[i].file >= head->files || run[i].pages == 0 || run[i].pages > BLADE_AHEAD_LONGEST) {
			return false;
		}
	}
	return at == end;
}

// The translator's files, carried by the EFI (tools/translator_files.py makes the pack; tests/translator_files.cpp checks this file).
// FILE: a file macOS looks for (dyld, usr/lib/hao/...). FOLDER: a folder of those. STUB: the Intel slice of one ARM-only program, named by
// that program's path. macOS sees it as a universal file: the header at 0, nothing, and the slice at 1 GiB. Its signature is also attached to
// Apple's file at that place, and signatures of one file must not overlap, so the place must be past the end of every program.
// The pack holds only the header page and, right after it, the slice.
// Little endian: head, entries sorted by hash, paths, contents. No allocation, no kernel calls.
#ifndef BLADE_TRANSLATOR_FILES_H
#define BLADE_TRANSLATOR_FILES_H
#include <stdint.h>
#include <string.h>
enum { BLADE_TF_FILE = 1, BLADE_TF_FOLDER = 2, BLADE_TF_STUB = 3, BLADE_TF_PAGE = 4096, BLADE_TF_SLICE = 0x40000000 };
struct blade_tf_head { char magic[8]; uint32_t entries, zero; uint64_t paths, data, total; };
struct blade_tf_entry {
	uint64_t hash, at, size, own_size;              // own_size: STUB only, the size of Apple's file it belongs to
	uint32_t path, path_len, kind, mode;
	uint32_t sign_at, sign_size, cpu, subcpu;       // STUB only: the slice's signature, from the slice's start, and its processor
	uint64_t arm_at;                                // STUB only: where Apple's own part starts in Apple's file, its
	uint8_t arm_hash[20]; uint32_t arm_hash_kind;   // fingerprint (cdhash) and the kind of hash: what macOS's programs may see
};
typedef char blade_tf_entry_is_96_bytes[sizeof(struct blade_tf_entry) == 96 ? 1 : -1];      // as in tools/translator_files.py
static inline uint64_t blade_tf_hash(uint32_t stub, const char *p, uint64_t n)
{
	uint64_t h = 0xcbf29ce484222325ull ^ stub;
	for (uint64_t i = 0; i < n; i++) h = (h ^ (uint8_t)p[i]) * 0x100000001b3ull;
	return h;
}
static inline const struct blade_tf_entry *blade_tf_entries(const uint8_t *pack) { return (const struct blade_tf_entry *)(pack + sizeof(struct blade_tf_head)); }
static inline int blade_tf_in(uint64_t at, uint64_t size, uint64_t end) { return at <= end && size <= end - at; }
static inline int blade_tf_valid(const uint8_t *pack, uint64_t size)
{
	const struct blade_tf_head *h = (const struct blade_tf_head *)pack;
	if (size < sizeof *h || memcmp(h->magic, "BLTRFS02", 8) || h->total != size || !h->entries || h->entries > 65536) return 0;
	if (h->paths != sizeof *h + (uint64_t)h->entries * sizeof(struct blade_tf_entry) || h->paths > h->data || h->data > size) return 0;
	const struct blade_tf_entry *e = blade_tf_entries(pack);
	for (uint32_t i = 0; i < h->entries; i++, e++) {
		if (i && e->hash <= e[-1].hash) return 0;
		if (e->kind < BLADE_TF_FILE || e->kind > BLADE_TF_STUB || !e->path_len || e->path_len > 1000 || (e->mode & ~0755u)) return 0;
		if (!blade_tf_in(e->path, e->path_len, h->data - h->paths) || !blade_tf_in(e->at, e->size, size - h->data)) return 0;
		const char *p = (const char *)pack + h->paths + e->path;
		if (p[0] == '/' || p[e->path_len - 1] == '/' || memchr(p, 0, e->path_len)) return 0;
		if (blade_tf_hash(e->kind == BLADE_TF_STUB, p, e->path_len) != e->hash) return 0;
		if (e->kind == BLADE_TF_STUB && (e->size <= BLADE_TF_PAGE || e->size > BLADE_TF_SLICE || e->own_size > BLADE_TF_SLICE || (e->own_size && (e->arm_at >= e->own_size || !e->arm_hash_kind || e->arm_hash_kind > 4)) || !e->sign_size || !blade_tf_in(e->sign_at, e->sign_size, e->size - BLADE_TF_PAGE))) return 0;
	}
	return 1;
}
// path: no leading slash.
static inline const struct blade_tf_entry *blade_tf_find(const uint8_t *pack, int stub, const char *path, uint64_t n)
{
	const struct blade_tf_head *h = (const struct blade_tf_head *)pack;
	const struct blade_tf_entry *e = blade_tf_entries(pack);
	const uint64_t want = blade_tf_hash(stub != 0, path, n);
	uint32_t lo = 0, hi = h->entries;
	while (lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;
		if (e[mid].hash < want) lo = mid + 1; else hi = mid;
	}
	if (lo == h->entries || e[lo].hash != want || e[lo].path_len != n || (e[lo].kind == BLADE_TF_STUB) != (stub != 0)) return 0;
	return memcmp(pack + h->paths + e[lo].path, path, n) ? 0 : &e[lo];
}
// The next thing in a folder, from entry number i on: its number, or the number of entries at the end. *name is not ended by a zero.
static inline uint32_t blade_tf_next(const uint8_t *pack, const struct blade_tf_entry *folder, uint32_t i, const char **name, uint32_t *n)
{
	const struct blade_tf_head *h = (const struct blade_tf_head *)pack;
	const struct blade_tf_entry *e = blade_tf_entries(pack);
	const char *paths = (const char *)pack + h->paths, *in = paths + folder->path;
	const uint32_t len = folder->path_len;
	for (; i < h->entries; i++) {
		const char *p = paths + e[i].path;
		if (e[i].kind == BLADE_TF_STUB || e[i].path_len <= len + 1 || p[len] != '/' || memcmp(p, in, len)) continue;
		if (memchr(p + len + 1, '/', e[i].path_len - len - 1)) continue;
		*name = p + len + 1;
		*n = e[i].path_len - len - 1;
		break;
	}
	return i;
}
// The size macOS sees, and the bytes at a place in it: *from is NULL for the empty part. Returns how many follow from there, 0 at the end.
static inline uint64_t blade_tf_size(const struct blade_tf_entry *e) { return e->kind == BLADE_TF_STUB ? BLADE_TF_SLICE + (e->size - BLADE_TF_PAGE) : e->size; }
static inline uint64_t blade_tf_run(const uint8_t *pack, const struct blade_tf_entry *e, uint64_t at, const uint8_t **from)
{
	const uint8_t *data = pack + ((const struct blade_tf_head *)pack)->data + e->at;
	*from = 0;
	if (at >= blade_tf_size(e)) return 0;
	if (e->kind != BLADE_TF_STUB) { *from = data + at; return e->size - at; }
	if (at < BLADE_TF_PAGE) { *from = data + at; return BLADE_TF_PAGE - at; }
	if (at < BLADE_TF_SLICE) return BLADE_TF_SLICE - at;
	*from = data + BLADE_TF_PAGE + (at - BLADE_TF_SLICE);
	return blade_tf_size(e) - at;
}
// Does this first page belong to a program with ARM code and no Intel code? Only the page is read.
static inline uint32_t blade_tf_be(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static inline int blade_tf_arm_only(const uint8_t *page, uint64_t size)
{
	if (size < 4096) return 0;
	if (blade_tf_be(page) == 0xcffaedfe) return blade_tf_be(page + 4) == 0x0c000001 && blade_tf_be(page + 12) == 0x02000000;   // thin, arm64, a program
	const uint32_t n = blade_tf_be(page + 4);
	int arm = 0;
	if (blade_tf_be(page) != 0xcafebabe || !n || n > 16) return 0;
	for (uint32_t i = 0; i < n; i++) {
		const uint32_t cpu = blade_tf_be(page + 8 + 20 * i);
		if (cpu == 0x01000007 || cpu == 7) return 0;
		arm |= cpu == 0x0100000c;
	}
	return arm;
}
#endif

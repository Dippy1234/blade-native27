// The translator (hao) comes from the EFI; Apple's files on the disk stay as Apple made them.
// An ARM-only program needs a small Intel slice (its hao stub) before the kernel can start it. hao's installer writes that slice into
// the file. Here the file is left alone, and a reader is shown "Apple's file plus the slice", put together as it is read.
// Plain C, no allocation, no kernel calls: tests/translator_view.cpp runs the same code. NOT IN THE KERNEL YET.
// NOT TO BE HOOKED INTO READS: macOS keeps one copy of a file in memory, so two views of one file would mix (STATUS.md, 02:30).
//
// Pack (little endian): "BLTRPK01", u32 entries, u32 pieces, u64 blob offset, u64 total; entries sorted by path hash; pieces; paths; blob.
#ifndef BLADE_TRANSLATOR_VIEW_H
#define BLADE_TRANSLATOR_VIEW_H
#include <stdint.h>
#include <string.h>
struct blade_tv_head { char magic[8]; uint32_t entries, pieces; uint64_t paths, blob, total; };
struct blade_tv_entry { uint64_t hash, own_size, view_size; uint32_t path, path_len, piece, pieces; };
enum { BLADE_TV_FILE = 0, BLADE_TV_PACK = 1 };          // from Apple's file; from the pack's blob. Gaps read as zeros.
struct blade_tv_piece { uint64_t at, from, size; uint32_t kind, zero; };

static inline uint64_t blade_tv_hash(const char *p, uint32_t n)
{
	uint64_t h = 0xcbf29ce484222325ull;
	for (uint32_t i = 0; i < n; i++) h = (h ^ (uint8_t)p[i]) * 0x100000001b3ull;
	return h;
}
static inline int blade_tv_within(uint64_t at, uint64_t size, uint64_t end) { return at <= end && size <= end - at; }

// Once, before the pack is used: every offset stays inside it, pieces are in order and do not overlap.
static inline int blade_tv_valid(const uint8_t *pack, uint64_t size)
{
	const struct blade_tv_head *h = (const struct blade_tv_head *)pack;
	if (size < sizeof *h || memcmp(h->magic, "BLTRPK01", 8) || h->total != size || h->entries > 65536 || h->pieces > 1048576) return 0;
	uint64_t want = sizeof *h + (uint64_t)h->entries * sizeof(struct blade_tv_entry) + (uint64_t)h->pieces * sizeof(struct blade_tv_piece);
	if (h->paths != want || h->paths > h->blob || h->blob > size) return 0;
	const struct blade_tv_entry *e = (const struct blade_tv_entry *)(h + 1);
	const struct blade_tv_piece *p = (const struct blade_tv_piece *)(e + h->entries);
	for (uint32_t i = 0; i < h->entries; i++) {
		if (i && e[i].hash <= e[i - 1].hash) return 0;
		if (!blade_tv_within(e[i].path, e[i].path_len, h->blob - h->paths) || !blade_tv_within(e[i].piece, e[i].pieces, h->pieces)) return 0;
		if (blade_tv_hash((const char *)pack + h->paths + e[i].path, e[i].path_len) != e[i].hash) return 0;
		uint64_t end = 0;
		for (uint32_t j = 0; j < e[i].pieces; j++) {
			const struct blade_tv_piece *q = &p[e[i].piece + j];
			if (q->at < end || !q->size || !blade_tv_within(q->at, q->size, e[i].view_size) || q->kind > BLADE_TV_PACK) return 0;
			if (!blade_tv_within(q->from, q->size, q->kind == BLADE_TV_FILE ? e[i].own_size : size - h->blob)) return 0;
			end = q->at + q->size;
		}
	}
	return 1;
}
// The entry for a path on the System volume (no leading slash). A file of another size is another version: not ours, left alone.
static inline const struct blade_tv_entry *blade_tv_find(const uint8_t *pack, const char *path, uint32_t n, uint64_t own_size)
{
	const struct blade_tv_head *h = (const struct blade_tv_head *)pack;
	const struct blade_tv_entry *e = (const struct blade_tv_entry *)(h + 1);
	uint64_t want = blade_tv_hash(path, n);
	uint32_t lo = 0, hi = h->entries;
	while (lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;
		if (e[mid].hash < want) lo = mid + 1; else hi = mid;
	}
	if (lo == h->entries || e[lo].hash != want || e[lo].path_len != n || e[lo].own_size != own_size) return 0;
	return memcmp(pack + h->paths + e[lo].path, path, n) ? 0 : &e[lo];
}
// Reads [at, at+size) of the view. own(context, offset, buffer, bytes) reads Apple's file: 0, or an error, which is passed on.
typedef int (*blade_tv_read_own)(void *context, uint64_t offset, uint8_t *to, uint64_t bytes);
static inline int blade_tv_read(const uint8_t *pack, const struct blade_tv_entry *e, uint64_t at, uint8_t *to, uint64_t size,
    blade_tv_read_own own, void *context, uint64_t *done)
{
	const struct blade_tv_head *h = (const struct blade_tv_head *)pack;
	const struct blade_tv_piece *p = (const struct blade_tv_piece *)((const struct blade_tv_entry *)(h + 1) + h->entries) + e->piece;
	*done = 0;
	if (at >= e->view_size) return 0;
	if (size > e->view_size - at) size = e->view_size - at;
	memset(to, 0, size);
	for (uint32_t j = 0; j < e->pieces; j++, p++) {
		uint64_t from = at > p->at ? at : p->at, end = at + size < p->at + p->size ? at + size : p->at + p->size;
		if (from >= end) continue;
		uint64_t source = p->from + (from - p->at);
		if (p->kind == BLADE_TV_PACK) memcpy(to + (from - at), pack + h->blob + source, end - from);
		else { int error = own(context, source, to + (from - at), end - from); if (error) return error; }
	}
	*done = size;
	return 0;
}
#endif

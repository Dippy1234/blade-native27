// Makes the Intel slice for any ARM program, from that program alone. No list and no macOS version in it: this is what lets an unchanged
// macOS, a later update or a new app start. The slice holds ten bytes of code (a jump into libhao, which translates the program inside its
// own process); everything else says who the program is. The rules are hao's (tools/hao-embed, tools/stub_identity_gate.py, MIT licence).
// Used by rootprobe/translator.c and, outside the kernel, by tests/translator_make.c. All input is untrusted: every read is bounded.
#ifndef BLADE_TRANSLATOR_MAKE_H
#define BLADE_TRANSLATOR_MAKE_H
#include <stdint.h>
#include <string.h>
#include "translator_files.h"
struct btm_io {
	void *ctx;                                                              // reads the program's file; 0 on success
	int (*read)(void *ctx, uint64_t at, void *to, uint32_t size);
	void (*sha256)(const void *data, uint64_t size, uint8_t out[32]);
	void *(*alloc)(uint64_t size);                                          // contents may be anything
	void (*free)(void *p, uint64_t size);
	uint64_t base, size;                                                    // the ARM part in the file
	int (*sha384)(const void *data, uint64_t size, uint8_t out[48]);        // may be NULL
};
enum { BTM_PAGE = 4096, BTM_MAX_COMMANDS = 256 << 10, BTM_MAX_SIGNATURE = 16 << 20, BTM_MAX_CARRIED = 4 << 20, BTM_MAX_SECTIONS = 48,
	BTM_MAX_ENTITLEMENTS = 256 << 10 };
enum { BTM_E_READ = 1, BTM_E_FORMAT, BTM_E_NOT_PROGRAM, BTM_E_UNSIGNED, BTM_E_SIGNATURE, BTM_E_VERSION, BTM_E_ENTITLEMENTS, BTM_E_BIG, BTM_E_MEMORY };
struct btm_result { uint32_t signature_at, signature_size, flags; uint8_t hash_type, hash[20]; };     // hash: the ARM part's own fingerprint

struct btm_buf { uint8_t *p; uint64_t n, cap; int bad; };
static inline void btm_put(struct btm_buf *b, const void *d, uint64_t n)
{
	if (b->bad || n > b->cap - b->n) { b->bad = 1; return; }
	if (d) memcpy(b->p + b->n, d, n); else memset(b->p + b->n, 0, n);
	b->n += n;
}
static inline void btm_32(struct btm_buf *b, uint32_t v) { btm_put(b, &v, 4); }
static inline void btm_64(struct btm_buf *b, uint64_t v) { btm_put(b, &v, 8); }
static inline void btm_be(struct btm_buf *b, uint32_t v) { v = __builtin_bswap32(v); btm_put(b, &v, 4); }
static inline void btm_align(struct btm_buf *b, uint64_t a) { btm_put(b, 0, (a - b->n % a) % a); }
static inline void btm_name16(struct btm_buf *b, const char *s) { char n[16] = {0}; for (int i = 0; i < 16 && s[i]; i++) n[i] = s[i]; btm_put(b, n, 16); }
static inline uint32_t btm_g32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint64_t btm_g64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline uint32_t btm_gbe(const uint8_t *p) { return __builtin_bswap32(btm_g32(p)); }
static inline int btm_is16(const uint8_t *p, const char *s) { char n[16] = {0}; for (int i = 0; i < 16 && s[i]; i++) n[i] = s[i]; return !memcmp(p, n, 16); }
static inline uint32_t btm_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static inline int btm_starts(const char *s, const char *with) { while (*with) if (*s++ != *with++) return 0; return 1; }
static inline int btm_same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
// The text inside a load command; NULL unless it ends there.
static inline const char *btm_text(const uint8_t *c, uint32_t size, uint32_t field)
{
	const uint32_t at = field + 4 <= size ? btm_g32(c + field) : size;
	if (at >= size) return 0;
	for (uint32_t i = at; i < size; i++) if (!c[i]) return (const char *)c + at;
	return 0;
}

// ---- entitlements. DER: 70 { 02 01 01, b0 { 30 { 0c KEY, VALUE }... sorted by key } }. XML: a plist with one dictionary.
static inline int btm_der(const uint8_t *p, uint64_t n, uint8_t *tag, uint64_t *head, uint64_t *len)
{
	if (n < 2) return -1;
	*tag = p[0]; uint64_t l = p[1], h = 2;
	if (l & 0x80) { int k = l & 0x7f; if (!k || k > 4 || n < 2 + (uint64_t)k) return -1; for (l = 0; k--; h++) l = l << 8 | p[h]; }
	if (l > n - h) return -1;
	*head = h; *len = l; return 0;
}
static inline void btm_der_head(struct btm_buf *b, uint8_t tag, uint64_t n)
{
	uint8_t h[6] = {tag}; int k = 1;
	if (n < 0x80) h[k++] = (uint8_t)n; else { int c = n > 0xffffff ? 4 : n > 0xffff ? 3 : n > 0xff ? 2 : 1; h[k++] = 0x80 | c; while (c--) h[k++] = (uint8_t)(n >> 8 * c); }
	btm_put(b, h, k);
}
static inline int btm_order(const uint8_t *a, uint64_t an, const char *b)
{
	const uint64_t bn = btm_len(b); const int c = memcmp(a, b, an < bn ? an : bn);
	return c ? c : an < bn ? -1 : an > bn;
}
static const char *const btm_add[] = {"com.apple.security.cs.allow-jit", "com.apple.security.cs.disable-library-validation"};
#define BTM_DYLD_ENV "com.apple.security.cs.allow-dyld-environment-variables"
#define BTM_NO_VALIDATION "com.apple.security.cs.disable-library-validation"
static inline void btm_der_true(struct btm_buf *b, const char *key)
{
	const uint32_t n = btm_len(key); static const uint8_t yes[] = {1, 1, 0xff};
	btm_der_head(b, 0x30, 2 + n + 3); btm_der_head(b, 0x0c, n); btm_put(b, key, n); btm_put(b, yes, 3);
}
// The program's own list (may be empty) with hao's two keys added and, if drop_env, one taken out. *has: it had "disable library validation".
static inline int btm_der_edit(struct btm_buf *out, struct btm_buf *work, const uint8_t *p, uint64_t n, int drop_env, int *has)
{
	uint8_t tag; uint64_t h, l; int next = 0;
	work->n = 0; *has = 0;
	if (n) {
		if (btm_der(p, n, &tag, &h, &l) || tag != 0x70) return -1;
		p += h; n = l;
		if (btm_der(p, n, &tag, &h, &l) || tag != 2 || l != 1 || p[h] != 1) return -1;
		p += h + l; n -= h + l;
		if (n && (btm_der(p, n, &tag, &h, &l) || tag != 0xb0)) return -1;
		if (n) { p += h; n = l; }
	}
	while (n) {
		uint64_t eh, el, kh, kl; const uint8_t *k;
		if (btm_der(p, n, &tag, &eh, &el) || tag != 0x30 || btm_der(p + eh, el, &tag, &kh, &kl) || tag != 0x0c) return -1;
		k = p + eh + kh;
		while (next < 2 && btm_order(k, kl, btm_add[next]) > 0) btm_der_true(work, btm_add[next++]);
		if (!btm_order(k, kl, BTM_NO_VALIDATION)) { const uint8_t *v = k + kl; if (el - kh - kl == 3 && v[0] == 1 && v[2]) *has = 1; }
		if (next < 2 && !btm_order(k, kl, btm_add[next])) btm_der_true(work, btm_add[next++]);
		else if (!(drop_env && !btm_order(k, kl, BTM_DYLD_ENV))) btm_put(work, p, eh + el);
		p += eh + el; n -= eh + el;
	}
	while (next < 2) btm_der_true(work, btm_add[next++]);
	const uint64_t inner = work->n, ih = inner < 0x80 ? 2 : inner < 0x100 ? 3 : inner < 0x10000 ? 4 : inner < 0x1000000 ? 5 : 6;
	static const uint8_t one[] = {2, 1, 1};
	btm_der_head(out, 0x70, 3 + ih + inner); btm_put(out, one, 3); btm_der_head(out, 0xb0, inner); btm_put(out, work->p, inner);
	return out->bad || work->bad ? -1 : 0;
}
// The same list as XML, written from the DER so the two always agree.
static inline int btm_xml_value(struct btm_buf *o, const uint8_t *p, uint64_t n, int deep);
static inline void btm_s(struct btm_buf *o, const char *s) { btm_put(o, s, btm_len(s)); }
static inline void btm_xml_text(struct btm_buf *o, const uint8_t *p, uint64_t n)
{
	for (; n--; p++) if (*p == '&') btm_s(o, "&amp;"); else if (*p == '<') btm_s(o, "&lt;"); else if (*p == '>') btm_s(o, "&gt;"); else btm_put(o, p, 1);
}
static inline int btm_xml_pairs(struct btm_buf *o, const uint8_t *p, uint64_t n, int deep)
{
	btm_s(o, "<dict>");
	while (n) {
		uint8_t t; uint64_t eh, el, kh, kl;
		if (btm_der(p, n, &t, &eh, &el) || t != 0x30 || btm_der(p + eh, el, &t, &kh, &kl) || t != 0x0c) return -1;
		btm_s(o, "<key>"); btm_xml_text(o, p + eh + kh, kl); btm_s(o, "</key>");
		if (btm_xml_value(o, p + eh + kh + kl, el - kh - kl, deep + 1)) return -1;
		p += eh + el; n -= eh + el;
	}
	btm_s(o, "</dict>"); return 0;
}
static inline int btm_xml_value(struct btm_buf *o, const uint8_t *p, uint64_t n, int deep)
{
	uint8_t t; uint64_t h, l;
	if (deep > 12 || btm_der(p, n, &t, &h, &l) || h + l != n) return -1;
	p += h;
	if (t == 1 && l == 1) { btm_s(o, *p ? "<true/>" : "<false/>"); return 0; }
	if (t == 0x0c) { btm_s(o, "<string>"); btm_xml_text(o, p, l); btm_s(o, "</string>"); return 0; }
	if (t == 0xb0) return btm_xml_pairs(o, p, l, deep);
	if (t == 0x30) {
		btm_s(o, "<array>");
		while (l) { uint8_t u; uint64_t eh, el; if (btm_der(p, l, &u, &eh, &el) || btm_xml_value(o, p, eh + el, deep + 1)) return -1; p += eh + el; l -= eh + el; }
		btm_s(o, "</array>"); return 0;
	}
	if (t == 2 && l && l <= 8) {
		int64_t v = (int8_t)p[0]; for (uint64_t i = 1; i < l; i++) v = (int64_t)((uint64_t)v << 8 | p[i]);
		char d[24]; int k = 23; uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v; d[k] = 0; do d[--k] = '0' + u % 10; while (u /= 10); if (v < 0) d[--k] = '-';
		btm_s(o, "<integer>"); btm_s(o, d + k); btm_s(o, "</integer>"); return 0;
	}
	return -1;
}

// ---- the slice
struct btm_sect { char sect[17], seg[17]; uint32_t maxprot, prot; uint64_t at, size; const uint8_t *given; uint32_t out; };
static inline int btm_carried(const uint8_t *sect, const uint8_t *seg, uint32_t prot, uint32_t flags)
{
	static const char *const text[] = {"__info_plist", "__config", "__launchd", "__launchctl", "__xpcproxy", "__launchd_plist"};
	static const char *const tool[] = {"__PAGEZERO", "__TEXT", "__DATA", "__DATA_CONST", "__DATA_DIRTY", "__AUTH", "__AUTH_CONST", "__LINKEDIT", "__OBJC", "__IMPORT", "__TEXT_EXEC", "__TPRO_CONST"};
	if (btm_is16(seg, "__TEXT")) { for (int i = 0; i < 6; i++) if (btm_is16(sect, text[i])) return 1; return 0; }
	for (int i = 0; i < 12; i++) if (btm_is16(seg, tool[i])) return 0;
	flags &= 0xff; return !(prot & 4) && flags != 1 && flags != 12 && flags != 18;
}
static inline void btm_dylib(struct btm_buf *b, uint32_t cmd, const char *name, uint32_t stamp, uint32_t current, uint32_t compat)
{
	const uint32_t n = btm_len(name) + 1, size = (24 + n + 7) & ~7u;
	btm_32(b, cmd); btm_32(b, size); btm_32(b, 24); btm_32(b, stamp); btm_32(b, current); btm_32(b, compat); btm_put(b, name, n); btm_align(b, 8);
}
static inline void btm_section(struct btm_buf *b, const char *sect, const char *seg, uint64_t base, uint32_t at, uint64_t size, uint32_t align, uint32_t flags, uint32_t r2)
{
	btm_name16(b, sect); btm_name16(b, seg); btm_64(b, base + at); btm_64(b, size); btm_32(b, at); btm_32(b, align); btm_32(b, 0); btm_32(b, 0); btm_32(b, flags); btm_32(b, 0); btm_32(b, r2); btm_32(b, 0);
}
static inline void btm_segment(struct btm_buf *b, const char *seg, uint64_t vm, uint64_t vmsize, uint64_t at, uint64_t size, uint32_t maxprot, uint32_t prot, uint32_t nsect, uint32_t flags)
{
	btm_32(b, 0x19); btm_32(b, 72 + 80 * nsect); btm_name16(b, seg); btm_64(b, vm); btm_64(b, vmsize); btm_64(b, at); btm_64(b, size); btm_32(b, maxprot); btm_32(b, prot); btm_32(b, nsect); btm_32(b, flags);
}
static inline void btm_uleb4(struct btm_buf *b, uint32_t v) { uint8_t u[4] = {(uint8_t)(v | 0x80), (uint8_t)(v >> 7 | 0x80), (uint8_t)(v >> 14 | 0x80), (uint8_t)(v >> 21 & 0x7f)}; btm_put(b, u, 4); }

struct btm_work { struct btm_sect s[BTM_MAX_SECTIONS]; };
static inline int btm_make_with(const struct btm_io *io, struct btm_buf *o, struct btm_result *res, struct btm_work *w, uint8_t *c, uint32_t csize, uint8_t *sig, uint32_t sigsize,
    uint8_t *carry, uint32_t room_carried, struct btm_buf *der, struct btm_buf *tmp, struct btm_buf *xml)
{
	const uint8_t *cd = 0, *der_in = 0, *xml_in = 0; uint32_t der_n = 0, xml_n = 0, best = 0;
	static const char hao[] = "/usr/lib/hao/libhao.dylib", ident_lib[] = "/usr/lib/hao/libhao_identity.dylib", sys[] = "/usr/lib/libSystem.B.dylib";
	// 1. the program's signature: who it is
	if (sigsize < 12 || btm_gbe(sig) != 0xfade0cc0) return BTM_E_SIGNATURE;
	const uint32_t blobs = btm_gbe(sig + 8);
	if (blobs > 64 || 12 + 8 * blobs > sigsize) return BTM_E_SIGNATURE;
	for (uint32_t i = 0; i < blobs; i++) {
		const uint32_t slot = btm_gbe(sig + 12 + 8 * i), at = btm_gbe(sig + 16 + 8 * i);
		if (at > sigsize - 8) return BTM_E_SIGNATURE;
		const uint32_t n = btm_gbe(sig + at + 4), magic = btm_gbe(sig + at);
		if (n < 8 || n > sigsize - at) return BTM_E_SIGNATURE;
		if (slot == 0 || (slot >= 0x1000 && slot < 0x1005)) {
			if (magic != 0xfade0c02 || n < 44) return BTM_E_SIGNATURE;
			const uint8_t kind = sig[at + 37]; const uint32_t rank = kind == 1 ? 1 : kind == 3 ? 2 : kind == 2 ? 3 : kind == 4 ? 4 : 0;
			if (rank > best) { best = rank; cd = sig + at; }
		} else if (slot == 7 && magic == 0xfade7172) { der_in = sig + at + 8; der_n = n - 8; }
		else if (slot == 5 && magic == 0xfade7171) { xml_in = sig + at + 8; xml_n = n - 8; }
	}
	if (!cd) return BTM_E_SIGNATURE;
	const uint32_t cdn = btm_gbe(cd + 4), version = btm_gbe(cd + 8), cflags = btm_gbe(cd + 12), hashes = btm_gbe(cd + 16), id = btm_gbe(cd + 20), special = btm_gbe(cd + 24);
	const uint8_t hsize = cd[36], htype = cd[37], platform = cd[38];
	if (id >= cdn || special > 64 || (uint64_t)special * hsize > hashes || hashes > cdn) return BTM_E_SIGNATURE;
	uint32_t idn = 0; while (id + idn < cdn && cd[id + idn]) idn++;
	if (id + idn >= cdn || !idn || idn > 1000) return BTM_E_SIGNATURE;
	uint8_t record[32] = {0}, h[48];
	if (htype == 2 || htype == 3) io->sha256(cd, cdn, h); else if (htype != 4 || !io->sha384 || io->sha384(cd, cdn, h)) return BTM_E_SIGNATURE;
	memcpy(record, "haoslice", 8); record[8] = 1; record[9] = htype; memcpy(record + 12, h, 20); memcpy(res->hash, h, 20); (void)version;
	if (der_n) {                                    // the list must be the one the program was signed with
		const uint32_t whole = der_n + 8, n = htype == 2 ? 32 : htype == 3 ? 20 : 48;
		if (htype == 4) { if (io->sha384(der_in - 8, whole, h)) return BTM_E_SIGNATURE; } else io->sha256(der_in - 8, whole, h);
		if (hsize != n || special < 7 || memcmp(cd + hashes - 7 * n, h, n)) return BTM_E_ENTITLEMENTS;
	}
	if (der_n > BTM_MAX_ENTITLEMENTS) return BTM_E_ENTITLEMENTS;
	if (!der_n && xml_n > 0) {                      // signed before Apple used DER: an empty list is the only one taken
		uint32_t keys = 0; for (uint32_t i = 0; i + 5 <= xml_n; i++) keys |= !memcmp(xml_in + i, "<key>", 5);
		if (keys) return BTM_E_ENTITLEMENTS;
	}
	int has = 0;
	if (btm_der_edit(der, tmp, der_in, der_n, 0, &has)) return BTM_E_ENTITLEMENTS;
	const int validated = (platform || (cflags & 0x12000)) && !has;                // the program may load only its own signer's libraries
	int env = 0;                                                                    // it lets DYLD_* variables in
	{ static const char key[] = BTM_DYLD_ENV "\1\1\xff"; for (uint64_t i = 0; i + sizeof key - 1 <= der_n; i++) env |= !memcmp(der_in + i, key, sizeof key - 1); }
	const int hard = validated || ((platform || (cflags & 0x10000)) && !env);
	if (validated) { der->n = 0; if (btm_der_edit(der, tmp, der_in, der_n, 1, &has)) return BTM_E_ENTITLEMENTS; }
	int asks_sandbox = 0;                                                          // a sandbox at start-up: see hao-embed exec_sandboxed
	{ static const char key[] = "com.apple.private.sandbox.profile"; for (uint64_t i = 0; i + sizeof key <= der->n; i++) if (!memcmp(der->p + i, key, sizeof key - 1) && (der->p[i + sizeof key - 1] == ':' || (i && der->p[i - 1] == sizeof key - 1))) asks_sandbox = 1; }
	{ uint8_t t; uint64_t hh, l, k; const uint8_t *p = der->p; uint64_t n = der->n;
	  btm_s(xml, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">");
	  if (btm_der(p, n, &t, &hh, &l) || btm_der(p + hh + 3, l - 3, &t, &k, &n) || btm_xml_pairs(xml, p + hh + 3 + k, n, 0)) return BTM_E_ENTITLEMENTS;
	  btm_s(xml, "</plist>\n"); if (xml->bad) return BTM_E_BIG; }

	// 2. its load commands
	uint64_t zero = 0, stack = 0; uint32_t ns = 0, versions = 0, count = 0, objc = 0, mainseen = 0, sysc = 0, syscompat = 0x10000, carried = 0; const uint8_t *uuid = 0;
	for (uint32_t at = 0, n; at < csize; at += n) {
		const uint8_t *q = c + at;
		if (csize - at < 8 || (n = btm_g32(q + 4)) < 8 || n % 4 || n > csize - at) return BTM_E_FORMAT;
		const uint32_t cmd = btm_g32(q);
		if (cmd == 0x19) {
			if (n < 72) return BTM_E_FORMAT;
			const uint32_t k = btm_g32(q + 64); if (k > (n - 72) / 80) return BTM_E_FORMAT;
			if (btm_is16(q + 8, "__PAGEZERO")) zero = btm_g64(q + 32);
			for (uint32_t i = 0; i < k; i++) {
				const uint8_t *x = q + 72 + 80 * i; const uint64_t size = btm_g64(x + 40); const uint32_t from = btm_g32(x + 48);
				if (!btm_carried(x, q + 8, btm_g32(q + 60), btm_g32(x + 64))) continue;
				if (ns >= BTM_MAX_SECTIONS - 2 || size > room_carried - carried) return BTM_E_BIG;
				if (from > io->size || size > io->size - from) return BTM_E_FORMAT;
				struct btm_sect *s = &w->s[ns++]; memcpy(s->sect, x, 16); memcpy(s->seg, q + 8, 16); s->maxprot = btm_g32(q + 56); s->prot = btm_g32(q + 60); s->at = from; s->size = size;
				if (size && io->read(io->ctx, io->base + from, carry + carried, (uint32_t)size)) return BTM_E_READ;
				s->given = carry + carried; carried += (uint32_t)size;
			}
		} else if (cmd == 0x32 || cmd == 0x24) { if (n < (cmd == 0x32 ? 24 : 16)) return BTM_E_FORMAT; versions++; if (cmd == 0x32 && btm_g32(q + 8) != 1 && btm_g32(q + 8) != 6) return BTM_E_VERSION; }  // macOS, or an iPad app made for it
		else if (cmd == 0x25 || cmd == 0x2f || cmd == 0x30) return BTM_E_VERSION;
		else if (cmd == 0x80000028) { if (n < 24) return BTM_E_FORMAT; stack = btm_g64(q + 16); mainseen = 1; }
		else if (cmd == 0x1b) { if (n < 24) return BTM_E_FORMAT; uuid = q + 8; }
		else if (cmd == 0xc || cmd == 0x80000018 || cmd == 0x8000001f || cmd == 0x20 || cmd == 0x80000023) {
			const char *name = btm_text(q, n, 8); if (n < 24 || !name) return BTM_E_FORMAT;
			objc |= btm_starts(name, "/usr/lib/libobjc.A.dylib") || btm_starts(name, "/System/Library/Frameworks/CoreFoundation.framework") || btm_starts(name, "/System/Library/Frameworks/Foundation.framework");
			if (btm_same(name, sys)) { sysc = btm_g32(q + 16); syscompat = btm_g32(q + 20); }
		}
	}
	if (!mainseen) return BTM_E_NOT_PROGRAM;
	if (versions != 1) return BTM_E_VERSION;
	if (!zero || zero % BTM_PAGE || zero > 1ull << 40) return BTM_E_FORMAT;
	static const uint8_t yes = 1; struct btm_sect *s;
	if (!objc) { s = &w->s[ns++]; memcpy(s->seg, "__TEXT", 6); memcpy(s->sect, "__hao_noreexec", 14); s->size = 1; s->given = &yes; }
	s = &w->s[ns++]; memcpy(s->seg, "__TEXT", 6); memcpy(s->sect, "__hao_slice", 11); s->size = 32; s->given = record;

	// 3. the slice, in two passes: the first only finds out how long the commands are
	uint32_t code = 0, dc = 0, link = 0, fix = 0, trie = 0, sym = 0, str = 0, sign = 0, end_text = 0, ntext = 0, uuid_at = 0;
	uint32_t fixn = 0, trien = 0; for (uint32_t i = 0; i < ns; i++) ntext += btm_is16((uint8_t *)w->s[i].seg, "__TEXT");
	uint32_t signsize = 0; const uint32_t outflags = 2 | (hard ? 0x10000 : 0) | (cflags & 0x1300) | (asks_sandbox && validated ? 0x2000 : 0);
	for (int pass = 0; pass < 2; pass++) {
		o->n = 0; count = 0;
#define BTM_CMD count++
		btm_put(o, 0, 32);
		BTM_CMD; btm_segment(o, "__PAGEZERO", 0, zero, 0, 0, 0, 0, 0, 0);
		BTM_CMD; btm_segment(o, "__TEXT", zero, end_text, 0, end_text, 5, 5, 3 + ntext, 0);
		btm_section(o, "__text", "__TEXT", zero, code, 10, 4, 0x80000400, 0); btm_section(o, "__stubs", "__TEXT", zero, code + 10, 6, 0, 0x80000408, 6); btm_section(o, "__cstring", "__TEXT", zero, code + 16, 11, 0, 2, 0);
		for (uint32_t i = 0; i < ns; i++) if (btm_is16((uint8_t *)w->s[i].seg, "__TEXT")) btm_section(o, w->s[i].sect, "__TEXT", zero, w->s[i].out, w->s[i].size, 0, 0, 0);
		BTM_CMD; btm_segment(o, "__DATA_CONST", zero + dc, BTM_PAGE, dc, BTM_PAGE, 3, 3, 2, 0x10);
		btm_section(o, "__got", "__DATA_CONST", zero, dc, 8, 3, 6, 0); btm_section(o, "__const", "__DATA_CONST", zero, dc + 8, 8, 3, 0, 0);
		uint32_t segs = 3;
		for (uint32_t i = 0; i < ns; i++) {
			if (btm_is16((uint8_t *)w->s[i].seg, "__TEXT")) continue;
			uint32_t k = 0, first = 1; uint64_t last = 0; for (uint32_t j = 0; j < i; j++) first &= memcmp(w->s[j].seg, w->s[i].seg, 16) != 0;
			if (!first) continue;
			for (uint32_t j = i; j < ns; j++) if (!memcmp(w->s[j].seg, w->s[i].seg, 16)) { k++; last = w->s[j].out + w->s[j].size; }
			const uint64_t size = (last - w->s[i].out + BTM_PAGE - 1) & ~(uint64_t)(BTM_PAGE - 1);
			BTM_CMD; segs++; btm_segment(o, w->s[i].seg, zero + w->s[i].out, size, w->s[i].out, size, w->s[i].maxprot & 3, w->s[i].prot & 3, k, 0);
			for (uint32_t j = i; j < ns; j++) if (!memcmp(w->s[j].seg, w->s[i].seg, 16)) btm_section(o, w->s[j].sect, w->s[j].seg, zero, w->s[j].out, w->s[j].size, 0, 0, 0);
		}
		const uint64_t link_n = sign + signsize - link;
		BTM_CMD; segs++; btm_segment(o, "__LINKEDIT", zero + link, (link_n + BTM_PAGE - 1) & ~(uint64_t)(BTM_PAGE - 1), link, link_n, 1, 1, 0, 0);
		BTM_CMD; btm_32(o, 0x80000034); btm_32(o, 16); btm_32(o, fix); btm_32(o, fixn);
		BTM_CMD; btm_32(o, 0x80000033); btm_32(o, 16); btm_32(o, trie); btm_32(o, trien);
		BTM_CMD; btm_32(o, 2); btm_32(o, 24); btm_32(o, sym); btm_32(o, 3); btm_32(o, str); btm_32(o, 64);
		BTM_CMD; btm_32(o, 0xb); btm_32(o, 80); btm_32(o, 0); btm_32(o, 0); btm_32(o, 0); btm_32(o, 2); btm_32(o, 2); btm_32(o, 1); btm_put(o, 0, 48);
		BTM_CMD; btm_32(o, 0xe); btm_32(o, 32); btm_32(o, 12); btm_put(o, "/usr/lib/dyld\0\0\0\0\0\0", 20);
		BTM_CMD; btm_32(o, 0x1b); btm_32(o, 24); uuid_at = (uint32_t)o->n; btm_put(o, 0, 16);
		for (uint32_t at = 0, n; at < csize; at += n) {
			const uint8_t *q = c + at; const uint32_t cmd = btm_g32(q); n = btm_g32(q + 4);
			if (cmd == 0x32 || cmd == 0x2a) { BTM_CMD; btm_put(o, q, n); }
			else if (cmd == 0x24) { BTM_CMD; btm_32(o, 0x32); btm_32(o, 24); btm_32(o, 1); btm_32(o, btm_g32(q + 8)); btm_32(o, btm_g32(q + 12)); btm_32(o, 0); }
		}
		BTM_CMD; btm_32(o, 0x80000028); btm_32(o, 24); btm_64(o, code); btm_64(o, stack);
		BTM_CMD; btm_dylib(o, 0xc, hao, 2, 0, 0); BTM_CMD; btm_dylib(o, 0xc, ident_lib, 2, 0, 0);
		uint32_t had = 0;
		for (uint32_t at = 0, n; at < csize; at += n) {         // its own libraries, so that they start in the same order; weak: one that is ARM-only is left to hao
			const uint8_t *q = c + at; const uint32_t cmd = btm_g32(q); n = btm_g32(q + 4);
			if (cmd != 0xc && cmd != 0x80000018 && cmd != 0x8000001f && cmd != 0x80000023) continue;
			const char *name = btm_text(q, n, 8);
			if (btm_same(name, sys)) { if (!had++) { BTM_CMD; btm_dylib(o, 0xc, name, 2, sysc, syscompat); } }
			else if (btm_starts(name, "/usr/lib/") || btm_starts(name, "/System/")) { BTM_CMD; btm_dylib(o, 0x80000018, name, 2, btm_g32(q + 16), btm_g32(q + 20)); }
		}
		if (!had) { BTM_CMD; btm_dylib(o, 0xc, sys, 2, 0, 0x10000); }
		BTM_CMD; btm_32(o, 0x8000001c); btm_32(o, 32); btm_32(o, 12); btm_put(o, "/usr/lib/hao\0\0\0\0\0\0\0", 20);
		for (uint32_t at = 0, n; at < csize; at += n) { const uint8_t *q = c + at; const uint32_t cmd = btm_g32(q); n = btm_g32(q + 4); if ((cmd == 0x8000001c || cmd == 0x27) && btm_text(q, n, 8)) { BTM_CMD; btm_put(o, q, n); btm_align(o, 8); } }
		BTM_CMD; btm_32(o, 0x1d); btm_32(o, 16); btm_32(o, sign); btm_32(o, signsize);
		if (o->bad) return BTM_E_BIG;
		const uint32_t commands = (uint32_t)o->n - 32;
		btm_align(o, 16); btm_put(o, 0, 32);
		code = (uint32_t)o->n;
		btm_put(o, 0, 27); btm_align(o, 16);
		for (uint32_t i = 0; i < ns; i++) if (btm_is16((uint8_t *)w->s[i].seg, "__TEXT")) { btm_align(o, 16); w->s[i].out = (uint32_t)o->n; btm_put(o, w->s[i].given, w->s[i].size); }
		btm_align(o, BTM_PAGE); end_text = dc = (uint32_t)o->n;
		btm_64(o, 1ull << 63 | 2ull << 51); btm_64(o, code + 16); btm_align(o, BTM_PAGE);
		for (uint32_t i = 0; i < ns; i++) {
			if (btm_is16((uint8_t *)w->s[i].seg, "__TEXT")) continue;
			uint32_t first = 1; for (uint32_t j = 0; j < i; j++) first &= memcmp(w->s[j].seg, w->s[i].seg, 16) != 0;
			if (!first) continue;
			btm_align(o, BTM_PAGE);
			for (uint32_t j = i; j < ns; j++) if (!memcmp(w->s[j].seg, w->s[i].seg, 16)) { btm_align(o, 16); w->s[j].out = (uint32_t)o->n; btm_put(o, w->s[j].given, w->s[j].size); }
		}
		btm_align(o, BTM_PAGE); link = fix = (uint32_t)o->n;
		// what dyld fills in: libhao's entry point, and the address of the log format
		const uint32_t starts = (4 + 4 * segs + 7) & ~7u;
		btm_32(o, 0); btm_32(o, 32); btm_32(o, 32 + starts + 24); btm_32(o, 32 + starts + 28); btm_32(o, 1); btm_32(o, 1); btm_32(o, 0); btm_32(o, 0);
		btm_32(o, segs); for (uint32_t i = 0; i < segs; i++) btm_32(o, i == 2 ? starts : 0); btm_align(o, 8);
		btm_32(o, 24); btm_put(o, "\0\x10\6\0", 4); btm_64(o, dc); btm_32(o, 0); btm_put(o, "\1\0\0\0", 4);
		btm_32(o, 1 | 1 << 9); btm_put(o, "\0_hao_self_main", 16); btm_align(o, 8); fixn = (uint32_t)o->n - fix;
		trie = (uint32_t)o->n;                                  // exported names: _hao_oslog_format, _mh_execute_header... as a prefix tree
		{ static const char a[] = "_mh_execute_header", b2[] = "hao_oslog_format"; const uint32_t n1 = 5 + 2 + sizeof a + 1 + sizeof b2 + 1;
		  btm_put(o, "\0\1_\0\5", 5); btm_put(o, "\0\2", 2); btm_put(o, a, sizeof a); uint8_t x = (uint8_t)n1; btm_put(o, &x, 1); btm_put(o, b2, sizeof b2); x = (uint8_t)(x + 7); btm_put(o, &x, 1);
		  btm_put(o, "\5\0", 2); btm_uleb4(o, 0); btm_put(o, "\0", 1); btm_put(o, "\5\0", 2); btm_uleb4(o, dc + 8); btm_put(o, "\0", 1); btm_align(o, 8); }
		trien = (uint32_t)o->n - trie;
		sym = (uint32_t)o->n; btm_32(o, 2); btm_put(o, "\x0f\1\x10\0", 4); btm_64(o, zero); btm_32(o, 22); btm_put(o, "\x0f\1\0\0", 4); btm_64(o, zero + dc + 8); btm_32(o, 40); btm_put(o, "\1\0\0\1", 4); btm_64(o, 0);
		str = (uint32_t)o->n; { static const char t[64] = " \0__mh_execute_header\0_hao_oslog_format\0_hao_self_main"; btm_put(o, t, 64); }
		btm_align(o, 16); sign = (uint32_t)o->n;
		signsize = 12 + 8 * 4 + (88 + idn + 1 + 32 * 7 + 32 * ((sign + BTM_PAGE - 1) / BTM_PAGE)) + 12 + 8 + (uint32_t)xml->n + 8 + (uint32_t)der->n; signsize = (signsize + 15) & ~15u;
		if (o->bad) return BTM_E_BIG;
		if (pass) {
			uint8_t *p = o->p; const uint32_t head[8] = {0xfeedfacf, 0x01000007, 3, 2, count, commands, 0x85, 0}; memcpy(p, head, 32);
			const uint32_t f = 0x200085 | (res->flags & 0x1020000); memcpy(p + 24, &f, 4);
			static const uint8_t jump[10] = {0x55, 0x48, 0x89, 0xe5, 0x5d, 0xe9, 0, 0, 0, 0}; memcpy(p + code, jump, 10);
			p[code + 10] = 0xff; p[code + 11] = 0x25; const uint32_t rel = dc - (code + 16); memcpy(p + code + 12, &rel, 4); memcpy(p + code + 16, "%{public}s", 11);
			uint8_t d[32]; if (uuid) memcpy(p + uuid_at, uuid, 16); io->sha256(p, sign, d); d[6] = (d[6] & 0xf) | 0x80; d[8] = (d[8] & 0x3f) | 0x80; memcpy(p + uuid_at, d, 16);
		}
	}
	// 4. its own signature: made here, without Apple's or anybody's key
	const uint32_t slots = (sign + BTM_PAGE - 1) / BTM_PAGE, cdlen = 88 + idn + 1 + 32 * 7 + 32 * slots, at0 = 12 + 32, at2 = at0 + cdlen, at5 = at2 + 12, at7 = at5 + 8 + (uint32_t)xml->n, all = at7 + 8 + (uint32_t)der->n;
	btm_be(o, 0xfade0cc0); btm_be(o, all); btm_be(o, 4); btm_be(o, 0); btm_be(o, at0); btm_be(o, 2); btm_be(o, at2); btm_be(o, 5); btm_be(o, at5); btm_be(o, 7); btm_be(o, at7);
	const uint64_t cdat = o->n;
	btm_be(o, 0xfade0c02); btm_be(o, cdlen); btm_be(o, 0x20400); btm_be(o, outflags); btm_be(o, 88 + idn + 1 + 32 * 7); btm_be(o, 88); btm_be(o, 7); btm_be(o, slots); btm_be(o, sign);
	btm_put(o, "\x20\2\0\x0c", 4); btm_be(o, 0); btm_be(o, 0); btm_be(o, 0); btm_be(o, 0); btm_be(o, 0); btm_be(o, 0); btm_be(o, 0); btm_be(o, 0); btm_be(o, 0); btm_be(o, end_text); btm_be(o, 0); btm_be(o, 1);
	if (o->n - cdat != 88) return BTM_E_FORMAT;
	btm_put(o, cd + id, idn + 1); const uint64_t hs = o->n; btm_put(o, 0, 32 * 7 + 32 * slots);
	if (o->bad || o->n + 12 + 16 + xml->n + der->n > o->cap) return BTM_E_BIG;
	btm_be(o, 0xfade0c01); btm_be(o, 12); btm_be(o, 0); btm_be(o, 0xfade7171); btm_be(o, 8 + (uint32_t)xml->n); btm_put(o, xml->p, xml->n); btm_be(o, 0xfade7172); btm_be(o, 8 + (uint32_t)der->n); btm_put(o, der->p, der->n);
	const uint64_t base = sign; uint8_t *z = o->p + hs + 32 * 7;                    // special slots count backwards from here
	io->sha256(o->p + base + at2, 12, z - 64); io->sha256(o->p + base + at5, 8 + xml->n, z - 32 * 5); io->sha256(o->p + base + at7, 8 + der->n, z - 32 * 7);
	if (htype == 2 && hsize == 32) { if (special >= 1) memcpy(z - 32, cd + hashes - 32, 32); if (special >= 3) memcpy(z - 96, cd + hashes - 96, 32); }   // Info.plist and the bundle's seal
	for (uint32_t i = 0; i < slots; i++) io->sha256(o->p + (uint64_t)i * BTM_PAGE, i + 1 < slots ? BTM_PAGE : sign - i * BTM_PAGE, z + 32 * i);
	btm_put(o, 0, sign + signsize - o->n);
	if (o->bad) return BTM_E_BIG;
	res->signature_at = sign; res->signature_size = signsize; res->flags = outflags; res->hash_type = htype;
	return 0;
}

// Makes the slice in *out (io->alloc, *cap bytes, the caller frees it); *size: how long it is. 0, or one of BTM_E_*.
static inline int btm_make(const struct btm_io *io, uint8_t **out, uint64_t *cap, uint64_t *size, struct btm_result *res)
{
	uint8_t head[32]; int e = BTM_E_MEMORY;
	*out = 0;
	if (io->size < 32 || io->read(io->ctx, io->base, head, 32)) return BTM_E_READ;
	if (btm_g32(head) != 0xfeedfacf || btm_g32(head + 4) != 0x0100000c) return BTM_E_FORMAT;
	if (btm_g32(head + 12) != 2) return BTM_E_NOT_PROGRAM;
	const uint32_t n = btm_g32(head + 20); if (n < 8 || n > BTM_MAX_COMMANDS || n > io->size - 32) return BTM_E_FORMAT;
	uint8_t *c = io->alloc(n), *sig = 0, *carry = 0, *room = 0; struct btm_work *w = 0; uint32_t sat = 0, sn = 0, some = 1, sections = 0, part = 0, ents = 0;
	if (!c) return e;
	if (io->read(io->ctx, io->base + 32, c, n)) { e = BTM_E_READ; goto done; }
	for (uint32_t at = 0, l; at < n; at += l) {
		if (n - at < 8 || (l = btm_g32(c + at + 4)) < 8 || l > n - at) { e = BTM_E_FORMAT; goto done; }
		if (btm_g32(c + at) == 0x1d) { if (l < 16 || sn) { e = BTM_E_FORMAT; goto done; } sat = btm_g32(c + at + 8); sn = btm_g32(c + at + 12); }
		if (btm_g32(c + at) != 0x19 || l < 72) continue;
		for (uint32_t i = 0; i < (l - 72) / 80 && i < btm_g32(c + at + 64); i++) {
			const uint8_t *x = c + at + 72 + 80 * i; const uint64_t z = btm_g64(x + 40);
			if (!btm_carried(x, c + at + 8, btm_g32(c + at + 60), btm_g32(x + 64))) continue;
			if (z > BTM_MAX_CARRIED - some || ++sections > BTM_MAX_SECTIONS) { e = BTM_E_BIG; goto done; }
			some += (uint32_t)z;
		}
	}
	if (!sn) { e = BTM_E_UNSIGNED; goto done; }
	if (sn < 12 || sat > io->size || sn > io->size - sat) { e = BTM_E_SIGNATURE; goto done; }
	if (sn > BTM_MAX_SIGNATURE) { e = BTM_E_BIG; goto done; }
	if (!(sig = io->alloc(sn))) goto done;
	if (io->read(io->ctx, io->base + sat, sig, sn)) { e = BTM_E_READ; goto done; }
	for (uint32_t i = 0; i < btm_gbe(sig + 8) && 20 + 8 * i <= sn && i < 64; i++) {
		const uint32_t at = btm_gbe(sig + 16 + 8 * i);
		if (btm_gbe(sig + 12 + 8 * i) == 7 && at <= sn - 8) ents = btm_gbe(sig + at + 4);
	}
	if (ents > BTM_MAX_ENTITLEMENTS) { e = BTM_E_BIG; goto done; }
	part = 4096 + 10 * ents;                        // as text the list is at most nine times as long
	carry = io->alloc(some); w = io->alloc(sizeof *w); room = io->alloc(3 * (uint64_t)part);
	*cap = 65536 + 3 * (uint64_t)n + some + BTM_PAGE * (uint64_t)sections + 2 * (uint64_t)part; *cap += *cap / 64; *out = io->alloc(*cap);
	if (!carry || !w || !room || !*out) goto done;
	memset(w, 0, sizeof *w);
	struct btm_buf o = {*out, 0, *cap, 0}, a = {room, 0, part, 0}, b = {room + part, 0, part, 0}, x = {room + 2 * (uint64_t)part, 0, part, 0};
	res->flags = btm_g32(head + 24);
	e = btm_make_with(io, &o, res, w, c, n, sig, sn, carry, some, &a, &b, &x); *size = o.n;
done:
	io->free(c, n); if (sig) io->free(sig, sn); if (carry) io->free(carry, some); if (w) io->free(w, sizeof *w); if (room) io->free(room, 3 * (uint64_t)part);
	if (e && *out) { io->free(*out, *cap); *out = 0; }
	return e;
}

// The ARM part hao runs, from the file's first page: arm64e first, then a newer kind of it, then arm64. 0 if there is none.
static inline int btm_pick(const uint8_t *page, uint64_t file, uint64_t *at, uint64_t *size)
{
	int best = 0;
	if (btm_g32(page) == 0xfeedfacf) { *at = 0; *size = file; return btm_g32(page + 4) == 0x0100000c; }
	if (btm_gbe(page) != 0xcafebabe) return 0;
	for (uint32_t i = 0; i < btm_gbe(page + 4) && i < 16; i++) {
		const uint8_t *q = page + 8 + 20 * i; const uint32_t sub = btm_gbe(q + 4), o = btm_gbe(q + 8), z = btm_gbe(q + 12);
		if (btm_gbe(q) != 0x0100000c || o > file || z > file - o) continue;
		const int rank = (sub & 0xffffff) != 2 ? 1 : (sub >> 24 == 0 || sub >> 24 == 0x80) ? 3 : 2;
		if (rank > best) { best = rank; *at = o; *size = z; }
	}
	return best != 0;
}

// The same as a pack with one entry (translator_files.h), so that the kernel serves it like the ones made beforehand. page: the file's first;
// path: without the leading slash. *pack comes from io->alloc.
static inline int btm_make_pack(struct btm_io *io, const uint8_t *page, uint64_t file, const char *path, uint32_t path_len, uint8_t **pack, uint64_t *pack_size)
{
	struct btm_result r; uint8_t *out; uint64_t cap, n; int e;
	*pack = 0;
	if (file >= BLADE_TF_SLICE || !path_len || path_len > 1000) return BTM_E_BIG;
	if (!btm_pick(page, file, &io->base, &io->size)) return BTM_E_FORMAT;
	if ((e = btm_make(io, &out, &cap, &n, &r))) return e;
	struct blade_tf_head h = {.entries = 1, .paths = sizeof h + sizeof(struct blade_tf_entry)}; memcpy(h.magic, "BLTRFS02", 8);
	h.data = (h.paths + path_len + 15) & ~15ull; h.total = h.data + BLADE_TF_PAGE + n;
	struct blade_tf_entry t = {.hash = blade_tf_hash(1, path, path_len), .size = BLADE_TF_PAGE + n, .own_size = file, .path_len = path_len, .kind = BLADE_TF_STUB, .mode = 0755,
		.sign_at = r.signature_at, .sign_size = r.signature_size, .cpu = 0x01000007, .subcpu = 3, .arm_at = io->base, .arm_hash_kind = r.hash_type};
	memcpy(t.arm_hash, r.hash, 20);
	uint8_t *p = io->alloc(h.total);
	if (p) {
		memset(p, 0, h.data + BLADE_TF_PAGE); memcpy(p, &h, sizeof h); memcpy(p + sizeof h, &t, sizeof t); memcpy(p + h.paths, path, path_len);
		const uint32_t fat[7] = {0xcafebabe, 1, 0x01000007, 3, BLADE_TF_SLICE, (uint32_t)n, 14};
		for (int i = 0; i < 7; i++) { const uint32_t v = __builtin_bswap32(fat[i]); memcpy(p + h.data + 4 * i, &v, 4); }
		memcpy(p + h.data + BLADE_TF_PAGE, out, n);
		if (!blade_tf_valid(p, h.total)) { io->free(p, h.total); p = 0; e = BTM_E_FORMAT; }
	} else e = BTM_E_MEMORY;
	io->free(out, cap); *pack = p; *pack_size = h.total;
	return e;
}
#endif

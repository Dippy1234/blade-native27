// Shaders built before LLVM 7 (games of about 2018 to 2020) give llvm.memcpy, memmove and memset an i32 alignment before the last flag:
// void(i8*, i8 addrspace(3)*, i64, i32, i1). The shader library here only knows the form without it and refuses the whole shader.
// This takes that number out of the declaration's type and out of every call. The file keeps its length and every block its place:
// a call is filled up with a longer spelling of the same numbers, the list of types with an unused abbreviation. The file's SHA-256 of the program is made again.
// Anything unexpected: no change.
#pragma once
#include <cstdint>
#include <cstring>
#include <CommonCrypto/CommonDigest.h>
#include <set>
#include <string>
#include <vector>
namespace blade_old_copy {
struct Bad {};
struct Bits {
    const uint8_t *p; uint64_t n, at;   // n and at in bits
    uint64_t fixed(unsigned w) {
        if (w > 64 || at + w > n) throw Bad();
        uint64_t v = 0;
        for (unsigned i = 0; i < w; i++, at++) v |= (uint64_t)(p[at >> 3] >> (at & 7) & 1) << i;
        return v;
    }
    uint64_t vbr(unsigned w) {
        if (w < 2 || w > 32) throw Bad();
        uint64_t v = 0;
        for (unsigned s = 0;; s += w - 1) {
            uint64_t c = fixed(w), top = 1ull << (w - 1);
            if (s < 64) v |= (c & (top - 1)) << s;
            if (!(c & top)) return v;
            if (s > 70) throw Bad();
        }
    }
    void align() { at = (at + 31) & ~31ull; if (at > n) throw Bad(); }
};
struct Out {
    std::vector<bool> b;
    void fixed(uint64_t v, unsigned w) { for (unsigned i = 0; i < w; i++) b.push_back(v >> i & 1); }
    void vbr(uint64_t v, unsigned w, unsigned more = 0) {   // more: chunks that add nothing
        uint64_t top = 1ull << (w - 1);
        while (v >= top) { fixed((v & (top - 1)) | top, w); v >>= w - 1; }
        fixed(v | (more ? top : 0), w);
        for (; more; more--) fixed(more > 1 ? top : 0, w);
    }
};
struct Op { int kind; uint64_t v; };   // 0 literal, else 1 fixed, 2 vbr, 3 array, 4 char6, 5 blob
typedef std::vector<Op> Abbrev;
struct Record { unsigned id = 0; uint64_t code = 0; std::vector<uint64_t> ops, from, to; uint64_t blob = 0, blobSize = 0; };
static const char *const kChar6 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._";
static inline Abbrev readAbbrev(Bits &r) {
    Abbrev a;
    for (uint64_t n = r.vbr(5); n; n--) {
        if (r.fixed(1)) { a.push_back({0, r.vbr(8)}); continue; }
        int k = (int)r.fixed(3);
        if (k < 1 || k > 5) throw Bad();
        a.push_back({k, k < 3 ? r.vbr(5) : 0});
    }
    return a;
}
static inline uint64_t scalar(Bits &r, const Op &o) {
    if (o.kind == 0) return o.v;
    if (o.kind == 1) return o.v ? r.fixed((unsigned)o.v) : 0;
    if (o.kind == 2) return o.v ? r.vbr((unsigned)o.v) : 0;
    if (o.kind == 4) return (uint8_t)kChar6[r.fixed(6)];
    throw Bad();
}
static inline Record readRecord(Bits &r, unsigned id, const std::vector<Abbrev> &abbrevs) {
    Record c; c.id = id;
    auto put = [&](uint64_t from, uint64_t v) { c.ops.push_back(v); c.from.push_back(from); c.to.push_back(r.at); };
    if (id == 3) {
        c.code = r.vbr(6);
        for (uint64_t n = r.vbr(6); n; n--) { uint64_t f = r.at; put(f, r.vbr(6)); }
        return c;
    }
    if (id - 4 >= abbrevs.size()) throw Bad();
    const Abbrev &a = abbrevs[id - 4];
    if (a.empty()) throw Bad();
    c.code = scalar(r, a[0]);
    for (size_t i = 1; i < a.size(); i++) {
        if (a[i].kind == 3) {
            if (i + 1 >= a.size() || a[i + 1].kind == 0) throw Bad();
            for (uint64_t n = r.vbr(6); n; n--) { uint64_t f = r.at; put(f, scalar(r, a[i + 1])); }
            break;
        }
        if (a[i].kind == 5) { c.blobSize = r.vbr(6); r.align(); if (c.blobSize > (r.n - r.at) / 8) throw Bad(); c.blob = r.at; r.at += c.blobSize * 8; r.align(); break; }
        uint64_t f = r.at; put(f, scalar(r, a[i]));
    }
    return c;
}
struct Type { char kind = '?'; uint64_t a = 0, b = 0; std::vector<uint64_t> fn; };   // i integer, p pointer, v void, f function
struct Function { uint64_t name, size, type, value; bool body; };
struct Module {
    uint8_t *p; uint64_t n;                                  // the stream, from "BC C0 DE"
    std::vector<std::vector<Abbrev>> info{64};
    std::vector<Type> types;
    std::vector<Function> functions;
    std::vector<std::string> names; std::string strtab; bool haveStrtab = false;
    uint64_t values = 0;
    std::set<uint64_t> old;                                  // types to change
    std::vector<std::pair<uint64_t, std::vector<bool>>> changes;
    int pass = 0, calls = 0;

    void typeRecord(const Record &c) {
        Type t; bool counts = true;
        if (c.code == 2) t.kind = 'v';
        else if (c.code == 7 && c.ops.size() == 1) t.kind = 'i', t.a = c.ops[0];
        else if (c.code == 8 && c.ops.size() >= 1) t.kind = 'p', t.a = c.ops[0], t.b = c.ops.size() > 1 ? c.ops[1] : 0;
        else if (c.code == 21 && c.ops.size() >= 2) t.kind = 'f', t.fn.assign(c.ops.begin() + 1, c.ops.end()), t.a = c.ops[0];
        else if (c.code == 1 || c.code == 19) counts = false;   // the count, a struct's name
        if (counts) types.push_back(t);
    }
    bool is(uint64_t t, char kind, uint64_t a) const { return t < types.size() && types[t].kind == kind && (kind == 'v' || types[t].a == a); }
    bool bytePointer(uint64_t t) const { return t < types.size() && types[t].kind == 'p' && is(types[t].a, 'i', 8); }
    bool oldShape(uint64_t t) const {
        if (t >= types.size() || types[t].kind != 'f' || types[t].a || types[t].fn.size() != 6) return false;
        const auto &f = types[t].fn;
        return is(f[0], 'v', 0) && bytePointer(f[1]) && (bytePointer(f[2]) || is(f[2], 'i', 8)) && (is(f[3], 'i', 64) || is(f[3], 'i', 32)) &&
               is(f[4], 'i', 32) && is(f[5], 'i', 1);
    }
    std::string name(const Function &f) const {
        if (haveStrtab) return f.name + f.size <= strtab.size() ? strtab.substr(f.name, f.size) : "";
        return f.value < names.size() ? names[f.value] : "";
    }
    // the list of types again, without the number; the same length in words
    void rewriteTypes(uint64_t start, uint64_t end, const std::vector<std::pair<uint64_t, uint64_t>> &cut, const std::vector<std::pair<uint64_t, uint64_t>> &count,
                      uint64_t tail, unsigned width) {
        Out o; Bits r{p, n * 8, start}; size_t i = 0, k = 0;
        while (r.at < tail) {
            if (k < count.size() && r.at == count[k].first) { uint64_t v = r.vbr(6); if (r.at != count[k].second) throw Bad(); o.vbr(v - 1, 6); k++; continue; }
            if (i < cut.size() && r.at == cut[i].first) { r.at = cut[i].second; i++; continue; }
            o.b.push_back(r.fixed(1));
        }
        if (i != cut.size() || k != count.size()) throw Bad();
        uint64_t room = end - start;
        while (o.b.size() + width + 32 <= room) {   // an unused abbreviation of literals
            uint64_t left = room - o.b.size() - width, head = width + 5;
            uint64_t m = left > head ? (left - head) / 9 : 0;
            if (!m) throw Bad();
            if (m > 15) m = 15;
            o.fixed(2, width); o.vbr(m, 5);
            for (uint64_t j = 0; j < m; j++) { o.fixed(1, 1); o.vbr(0, 8); }
        }
        o.fixed(0, width);
        if (o.b.size() > room || room - o.b.size() >= 32) throw Bad();
        while (o.b.size() < room) o.b.push_back(false);
        changes.push_back({start, o.b});
    }
    void block(Bits &r, unsigned id, unsigned width, uint64_t end, int depth) {
        if (depth > 8 || width < 2 || width > 32) throw Bad();
        std::vector<Abbrev> abbrevs = id < info.size() ? info[id] : std::vector<Abbrev>();
        uint64_t start = r.at; int64_t about = -1;
        std::vector<std::pair<uint64_t, uint64_t>> cut, count;
        size_t typeAt = 0;
        while (r.at < end) {
            uint64_t before = r.at; unsigned a = (unsigned)r.fixed(width);
            if (a == 0) {
                r.align();
                if (r.at != end) throw Bad();
                if (id == 17 && pass == 1 && !cut.empty()) rewriteTypes(start, end, cut, count, before, width);
                return;
            }
            if (a == 1) { sub(r, id, depth); continue; }
            if (a == 2) {
                Abbrev x = readAbbrev(r);
                if (id == 0) { if (about < 0 || about >= (int64_t)info.size()) throw Bad(); if (!pass) info[(size_t)about].push_back(x); }
                else abbrevs.push_back(x);
                continue;
            }
            Record c = readRecord(r, a, abbrevs);
            if (id == 0) { if (c.code == 1 && !c.ops.empty()) about = (int64_t)c.ops[0]; }
            else if (id == 17 && !pass) typeRecord(c);
            else if (id == 17) {
                if (c.code != 1 && c.code != 19) {
                    if (old.count(typeAt)) {
                        // [vararg, result, four parameters, flag]: the sixth number goes, the count before the numbers is one less
                        if (c.ops.size() != 7) throw Bad();
                        Bits q{p, n * 8, before}; q.fixed(width);
                        uint64_t f, t;
                        if (a == 3) { q.vbr(6); f = q.at; q.vbr(6); t = q.at; }
                        else {
                            const Abbrev &x = abbrevs[a - 4];
                            if (x.size() != 4 || x[0].kind || x[2].kind != 3) throw Bad();
                            scalar(q, x[1]); f = q.at; q.vbr(6); t = q.at;
                        }
                        count.push_back({f, t}); cut.push_back({c.from[5], c.to[5]});
                    }
                    typeAt++;
                }
            } else if (id == 8 && !pass) {
                size_t s = haveStrtab ? 2 : 0;
                if (c.code == 8) { if (c.ops.size() < s + 3) throw Bad(); functions.push_back({c.ops[0], s ? c.ops[1] : 0, c.ops[s], values, !c.ops[s + 2]}); values++; }
                else if (c.code == 7 || c.code == 14 || c.code == 9 || c.code == 15) values++;
            } else if (id == 14 && depth == 2 && !pass && (c.code == 1 || c.code == 3)) {
                size_t s = c.code == 1 ? 1 : 2;
                if (c.ops.size() >= s && c.ops[0] < 1u << 20) { if (names.size() <= c.ops[0]) names.resize(c.ops[0] + 1); names[c.ops[0]].assign(c.ops.begin() + s, c.ops.end()); }
            } else if (id == 12 && pass == 1 && c.code == 34) call(c, a);
        }
        throw Bad();
    }
    void call(const Record &c, unsigned a) {
        if (c.ops.size() < 4) throw Bad();
        size_t t = 2 + (c.ops[1] >> 17 & 1);
        if (!(c.ops[1] >> 15 & 1)) throw Bad();          // no type in the call: such a file is older still
        if (t >= c.ops.size() || !old.count(c.ops[t])) return;
        if (a != 3 || c.ops.size() != t + 7) throw Bad();
        size_t drop = t + 5; Out o;                       // type, function, then to, from, length, alignment, flag
        uint64_t bits = c.to.back() - c.from[0], used = 0;
        for (size_t i = 0; i < c.ops.size(); i++) if (i != drop) used += c.to[i] - c.from[i];
        unsigned more = (unsigned)((bits - used) / 6);
        // the count of numbers stands right before the first one; both counts fit one chunk
        if (c.ops.size() > 31) throw Bad();
        Out k; k.vbr(c.ops.size() - 1, 6); changes.push_back({c.from[0] - 6, k.b});
        for (size_t i = 0; i < c.ops.size(); i++) {
            if (i == drop) continue;
            Bits q{p, n * 8, c.from[i]};
            if (i + 1 < c.ops.size()) while (q.at < c.to[i]) o.b.push_back(q.fixed(1));
            else { unsigned had = (unsigned)((c.to[i] - c.from[i]) / 6); Out z; z.vbr(c.ops[i], 6); if (z.b.size() != had * 6) throw Bad(); o.vbr(c.ops[i], 6, more); }
        }
        if (o.b.size() != bits) throw Bad();
        changes.push_back({c.from[0], o.b}); calls++;
    }
    void sub(Bits &r, unsigned in, int depth) {
        unsigned id = (unsigned)r.vbr(8), width = (unsigned)r.vbr(4);
        r.align();
        uint64_t end = r.fixed(32) * 32 + r.at;
        if (end > n * 8) throw Bad();
        bool want = id == 0 || id == 8 || id == 17 || (id == 14 && in == 8 && !pass) || (id == 12 && pass == 1);
        if (!want) { r.at = end; return; }
        block(r, id, width, end, depth + 1);
    }
    void strings() {   // the names, a block of their own after the module
        Bits r{p, n * 8, 32};
        while (r.at + 64 <= n * 8) {
            if (r.fixed(2) != 1) return;
            unsigned id = (unsigned)r.vbr(8), width = (unsigned)r.vbr(4); r.align();
            uint64_t end = r.fixed(32) * 32 + r.at;
            if (end > n * 8) throw Bad();
            if (id == 23) {
                std::vector<Abbrev> abbrevs; uint64_t a;
                while ((a = r.fixed(width)) != 0) {
                    if (a == 2) { abbrevs.push_back(readAbbrev(r)); continue; }
                    if (a == 1) throw Bad();
                    Record c = readRecord(r, (unsigned)a, abbrevs);
                    if (c.code == 1 && c.blob) strtab.assign((const char *)p + c.blob / 8, c.blobSize), haveStrtab = true;
                }
            }
            r.at = end;
        }
    }
    void walk() { Bits r{p, n * 8, 32}; while (r.at + 64 <= n * 8) { if (r.fixed(2) != 1) return; sub(r, 99, 0); } }
    // only reads: is there something to change?
    bool wanted() {
        strings(); walk();
        std::set<uint64_t> others;
        for (const Function &f : functions) {
            std::string s = name(f);
            bool ours = !f.body && oldShape(f.type) && (!s.compare(0, 12, "llvm.memcpy.") || !s.compare(0, 13, "llvm.memmove.") || !s.compare(0, 12, "llvm.memset."));
            (ours ? old : others).insert(f.type);
        }
        if (old.empty()) return false;
        for (uint64_t t : old) if (others.count(t)) return false;   // another function has the same type
        return true;
    }
    int run() {                                                 // after wanted()
        pass = 1; walk();
        for (auto &c : changes) for (size_t i = 0; i < c.second.size(); i++) {
            uint64_t at = c.first + i; uint8_t m = (uint8_t)(1u << (at & 7));
            if (c.second[i]) p[at >> 3] |= m; else p[at >> 3] &= (uint8_t)~m;
        }
        return calls + 1;
    }
};
// Can this file hold such shaders at all? Looks at its start only. Apple's compiler for macOS 11 and later never writes them, and a file says for which macOS it was made.
// Without this every program that opened Apple's own image library (18 to 87 MB, thousands of programs) copied it and searched it for 12 seconds and more (Chess, 2026-12-27).
static inline bool possible(const uint8_t *d, size_t n) {
    if (n < 24 || memcmp(d, "MTLB", 4)) return n >= 24;         // several files in one: looked through
    const unsigned major = (unsigned)(d[12] | d[13] << 8);
    const bool mac = (d[4] | d[5] << 8) == 0x8001 && (d[11] & 0x7f) == 1;
    return !mac || major < 11;
}
// changes a shader file in place; the answer is how many of its programs changed
static inline int fix(uint8_t *d, size_t n) {
    int changed = 0;
    if (!memmem(d, n, "llvm.mem", 8)) return 0;
    size_t first = 0;                                           // where the first program begins: the fingerprints stand before it
    for (size_t i = 0; i + 20 <= n;) {
        uint8_t *w = (uint8_t *)memmem(d + i, n - i, "\xde\xc0\x17\x0b", 4);
        if (!w) break;
        uint32_t off, size; memcpy(&off, w + 8, 4); memcpy(&size, w + 12, 4);
        size_t left = n - (size_t)(w - d);
        if (off < 16 || off > left || size > left - off || size < 8 || size % 4 || memcmp(w + off, "BC\xc0\xde", 4)) { i = (size_t)(w - d) + 4; continue; }
        if (!first) first = (size_t)(w - d);
        try {
            Module m; m.p = w + off; m.n = size;
            {
                if (m.wanted()) {
                    // the fingerprint covers the wrapper and what fills it up to 16 bytes
                    uint8_t was[32], now[32], *print = nullptr; size_t length = 0;
                    for (size_t up : {1, 4, 8, 16}) {
                        length = (off + (size_t)size + up - 1) / up * up;
                        if (length > left) break;
                        CC_SHA256(w, (CC_LONG)length, was);
                        if ((print = (uint8_t *)memmem(d, first, was, 32)) || (print = (uint8_t *)memmem(d, (size_t)(w - d), was, 32))) break;
                    }
                    if (print && m.run()) { CC_SHA256(w, (CC_LONG)length, now); memcpy(print, now, 32); changed++; }
                }
            }
        } catch (const Bad &) {} catch (const std::exception &) {}
        i = (size_t)(w - d) + off + size;
    }
    return changed;
}
}

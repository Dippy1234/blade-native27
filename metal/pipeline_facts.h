// What a pipeline's shaders take: names, places, types. Read from the shaders themselves (AIR metadata), for programs that ask Metal for it when they make a
// pipeline; Frostpunk binds nothing without it. Drafted by Gemini (agy) 2026-12-24 to our description, checked and tested here.
#pragma once
#include "old_copy.h"
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#endif

namespace blade_pipeline {

enum class Stage { Unknown, Vertex, Fragment, Kernel, Object, Mesh };
enum class ArgKind { Buffer, Texture, Sampler, Threadgroup };
enum class Access { ReadOnly, ReadWrite, WriteOnly };
enum class TextureType {
    None, Tex1D, Tex1DArray, Tex2D, Tex2DArray, Tex2DMS,
    Cube, CubeArray, Tex3D, Tex2DMSArray, TextureBuffer
};
enum class DataType {
    None, Struct, Array, Pointer, Texture, Sampler,
    Float, Float2, Float3, Float4,
    Float2x2, Float2x3, Float2x4, Float3x2, Float3x3, Float3x4, Float4x2, Float4x3, Float4x4,
    Half, Half2, Half3, Half4,
    Half2x2, Half2x3, Half2x4, Half3x2, Half3x3, Half3x4, Half4x2, Half4x3, Half4x4,
    Int, Int2, Int3, Int4, UInt, UInt2, UInt3, UInt4,
    Short, Short2, Short3, Short4, UShort, UShort2, UShort3, UShort4,
    Char, Char2, Char3, Char4, UChar, UChar2, UChar3, UChar4,
    Bool, Bool2, Bool3, Bool4,
    Long, Long2, Long3, Long4, ULong, ULong2, ULong3, ULong4,
    BFloat, BFloat2, BFloat3, BFloat4
};

struct Member {
    uint64_t offset = 0;
    uint64_t size = 0;
    uint64_t arrayLength = 0;
    DataType dataType = DataType::None;
    std::string typeName;
    std::string name;
    std::vector<Member> members;
};

struct Arg {
    ArgKind kind = ArgKind::Buffer;
    uint64_t index = 0;
    uint64_t count = 1;
    uint64_t dataSize = 0;
    uint64_t alignment = 0;
    bool active = true;
    bool isDepth = false;
    Access access = Access::ReadOnly;
    DataType dataType = DataType::None;
    DataType textureDataType = DataType::None;
    TextureType textureType = TextureType::None;
    std::string name;
    std::string typeName;
    std::vector<Member> members;
};

struct Result {
    bool ok = false;
    Stage stage = Stage::Unknown;
    std::string functionName;
    std::vector<Arg> args;
};

namespace detail {

using blade_old_copy::Abbrev;
using blade_old_copy::Bad;
using blade_old_copy::Bits;
using blade_old_copy::Record;
using blade_old_copy::readAbbrev;
using blade_old_copy::readRecord;

inline std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

inline int64_t decodeSVBR(uint64_t v) {
    if ((v & 1u) == 0) return static_cast<int64_t>(v >> 1);
    if (v != 1u) return -static_cast<int64_t>(v >> 1);
    return std::numeric_limits<int64_t>::min();
}

struct TypeInfo { const char *name; DataType dt; uint32_t bytes; };

inline bool lookupBuiltin(std::string_view raw, DataType &dt, uint32_t &bytes) {
    std::string_view s = trim(raw);
    for (bool again = true; again;) {
        again = false;
        for (std::string_view p : {"const ", "device ", "constant ", "threadgroup ", "thread ", "metal::", "packed_"}) {
            if (s.starts_with(p)) { s.remove_prefix(p.size()); s = trim(s); again = true; }
        }
    }
    while (!s.empty() && (s.back() == '*' || s.back() == '&' || s.back() == ' ')) s.remove_suffix(1);
    static constexpr TypeInfo kTable[] = {
        {"float", DataType::Float, 4}, {"float2", DataType::Float2, 8}, {"float3", DataType::Float3, 16}, {"float4", DataType::Float4, 16},
        {"float2x2", DataType::Float2x2, 16}, {"float2x3", DataType::Float2x3, 32}, {"float2x4", DataType::Float2x4, 32},
        {"float3x2", DataType::Float3x2, 24}, {"float3x3", DataType::Float3x3, 48}, {"float3x4", DataType::Float3x4, 48},
        {"float4x2", DataType::Float4x2, 32}, {"float4x3", DataType::Float4x3, 64}, {"float4x4", DataType::Float4x4, 64},
        {"half", DataType::Half, 2}, {"half2", DataType::Half2, 4}, {"half3", DataType::Half3, 8}, {"half4", DataType::Half4, 8},
        {"half2x2", DataType::Half2x2, 8}, {"half2x3", DataType::Half2x3, 16}, {"half2x4", DataType::Half2x4, 16},
        {"half3x2", DataType::Half3x2, 12}, {"half3x3", DataType::Half3x3, 24}, {"half3x4", DataType::Half3x4, 24},
        {"half4x2", DataType::Half4x2, 16}, {"half4x3", DataType::Half4x3, 32}, {"half4x4", DataType::Half4x4, 32},
        {"int", DataType::Int, 4}, {"int32_t", DataType::Int, 4}, {"int2", DataType::Int2, 8}, {"int3", DataType::Int3, 16}, {"int4", DataType::Int4, 16},
        {"uint", DataType::UInt, 4}, {"uint32_t", DataType::UInt, 4}, {"uint2", DataType::UInt2, 8}, {"uint3", DataType::UInt3, 16}, {"uint4", DataType::UInt4, 16},
        {"short", DataType::Short, 2}, {"int16_t", DataType::Short, 2}, {"short2", DataType::Short2, 4}, {"short3", DataType::Short3, 8}, {"short4", DataType::Short4, 8},
        {"ushort", DataType::UShort, 2}, {"uint16_t", DataType::UShort, 2}, {"ushort2", DataType::UShort2, 4}, {"ushort3", DataType::UShort3, 8}, {"ushort4", DataType::UShort4, 8},
        {"char", DataType::Char, 1}, {"int8_t", DataType::Char, 1}, {"char2", DataType::Char2, 2}, {"char3", DataType::Char3, 4}, {"char4", DataType::Char4, 4},
        {"uchar", DataType::UChar, 1}, {"uint8_t", DataType::UChar, 1}, {"uchar2", DataType::UChar2, 2}, {"uchar3", DataType::UChar3, 4}, {"uchar4", DataType::UChar4, 4},
        {"bool", DataType::Bool, 1}, {"bool2", DataType::Bool2, 2}, {"bool3", DataType::Bool3, 4}, {"bool4", DataType::Bool4, 4},
        {"long", DataType::Long, 8}, {"int64_t", DataType::Long, 8}, {"long2", DataType::Long2, 16}, {"long3", DataType::Long3, 32}, {"long4", DataType::Long4, 32},
        {"ulong", DataType::ULong, 8}, {"uint64_t", DataType::ULong, 8}, {"ulong2", DataType::ULong2, 16}, {"ulong3", DataType::ULong3, 32}, {"ulong4", DataType::ULong4, 32},
        {"bfloat", DataType::BFloat, 2}, {"bfloat2", DataType::BFloat2, 4}, {"bfloat3", DataType::BFloat3, 8}, {"bfloat4", DataType::BFloat4, 8},
        {"sampler", DataType::Sampler, 0},
    };
    for (const auto &e : kTable) {
        if (s == e.name) { dt = e.dt; bytes = e.bytes; return true; }
    }
    if (s.starts_with("texture") || s.starts_with("depth")) { dt = DataType::Texture; bytes = 0; return true; }
    dt = DataType::None;
    bytes = 0;
    return false;
}

inline DataType parseDataType(std::string_view s) {
    DataType dt = DataType::None; uint32_t b = 0;
    lookupBuiltin(s, dt, b);
    return dt;
}

inline uint32_t approxTypeSize(std::string_view s) {
    DataType dt = DataType::None; uint32_t b = 0;
    lookupBuiltin(s, dt, b);
    return b;
}

inline void parseTextureType(std::string_view raw, TextureType &tt, DataType &elemDt, bool &depth, Access &acc, bool &hasAcc) {
    std::string_view s = trim(raw);
    for (std::string_view p : {"const ", "metal::"}) {
        if (s.starts_with(p)) { s.remove_prefix(p.size()); s = trim(s); }
    }
    if (s.starts_with("array<")) {
        s.remove_prefix(6);
        s = trim(s);
        if (s.starts_with("metal::")) s.remove_prefix(7);
    }
    size_t lt = s.find('<');
    std::string_view head = trim(lt == std::string_view::npos ? s : s.substr(0, lt));
    struct TexEntry { const char *name; TextureType tt; bool depth; };
    static constexpr TexEntry kTex[] = {
        {"texture1d", TextureType::Tex1D, false},
        {"texture1d_array", TextureType::Tex1DArray, false},
        {"texture2d", TextureType::Tex2D, false},
        {"texture2d_array", TextureType::Tex2DArray, false},
        {"texture2d_ms", TextureType::Tex2DMS, false},
        {"texturecube", TextureType::Cube, false},
        {"texturecube_array", TextureType::CubeArray, false},
        {"texture3d", TextureType::Tex3D, false},
        {"texture2d_ms_array", TextureType::Tex2DMSArray, false},
        {"texture_buffer", TextureType::TextureBuffer, false},
        {"depth2d", TextureType::Tex2D, true},
        {"depth2d_array", TextureType::Tex2DArray, true},
        {"depth2d_ms", TextureType::Tex2DMS, true},
        {"depth2d_ms_array", TextureType::Tex2DMSArray, true},
        {"depthcube", TextureType::Cube, true},
        {"depthcube_array", TextureType::CubeArray, true},
    };
    for (const auto &e : kTex) {
        if (head == e.name) { tt = e.tt; depth = e.depth; break; }
    }
    if (lt == std::string_view::npos) return;
    size_t gt = s.find('>', lt + 1);
    std::string_view inner = gt == std::string_view::npos ? s.substr(lt + 1) : s.substr(lt + 1, gt - lt - 1);
    size_t comma = inner.find(',');
    std::string_view p0 = trim(comma == std::string_view::npos ? inner : inner.substr(0, comma));
    elemDt = parseDataType(p0);
    if (comma != std::string_view::npos) {
        std::string_view p1 = trim(inner.substr(comma + 1));
        if (p1.starts_with("access::")) p1.remove_prefix(8);
        if (!hasAcc) {
            if (p1 == "write") { acc = Access::WriteOnly; hasAcc = true; }
            else if (p1 == "read_write") { acc = Access::ReadWrite; hasAcc = true; }
            else if (p1 == "read" || p1 == "sample") { acc = Access::ReadOnly; hasAcc = true; }
        }
    }
}

struct Parser {
    const uint8_t *p = nullptr;
    size_t len = 0;
    std::unordered_map<uint64_t, std::vector<Abbrev>> info;
    std::vector<bool> typeIsInt;
    struct Func { uint64_t off = 0, sz = 0, valId = 0; };
    std::vector<Func> funcs;
    std::unordered_map<uint64_t, std::string> valNames;
    std::string strtab;
    bool haveStrtab = false;
    uint64_t version = 0;
    struct Val { enum Kind { Other, Func, Int } kind = Other; int64_t v = 0; };
    std::vector<Val> values;
    uint64_t curConstType = 0;
    struct MD {
        enum Kind { Other, String, Value, Node } kind = Other;
        std::string s;
        uint64_t valId = 0;
        std::vector<uint64_t> ops;
    };
    std::vector<MD> mds;
    std::string pendingName;
    std::unordered_map<std::string, std::vector<uint64_t>> namedMd;

    std::string_view checkBlob(const Record &c, uint64_t end) const {
        if (!c.blob || (c.blob & 7u) || c.blob > end) throw Bad();
        uint64_t off = c.blob / 8;
        if (off > len || c.blobSize > len - off || c.blobSize > (end - c.blob) / 8) throw Bad();
        return {reinterpret_cast<const char *>(p + off), static_cast<size_t>(c.blobSize)};
    }

    std::string opsToString(const Record &c, size_t start, uint64_t end) const {
        if (start == 0 && c.blob) return std::string(checkBlob(c, end));
        std::string s;
        if (start < c.ops.size()) {
            s.reserve(c.ops.size() - start);
            for (size_t i = start; i < c.ops.size(); i++) s.push_back(static_cast<char>(c.ops[i] & 0xffu));
        }
        return s;
    }

    void scanStrtab() {
        Bits r{p, static_cast<uint64_t>(len) * 8, 32};
        while (r.at + 64 <= r.n) {
            if (r.fixed(2) != 1) return;
            unsigned id = static_cast<unsigned>(r.vbr(8));
            unsigned width = static_cast<unsigned>(r.vbr(4));
            r.align();
            uint64_t words = r.fixed(32);
            if (words > (r.n - r.at) / 32) throw Bad();
            uint64_t end = r.at + words * 32;
            if (id == 23) {
                if (width < 2 || width > 32) throw Bad();
                Bits sub{p, end, r.at};
                std::vector<Abbrev> abbrevs;
                while (sub.at < end) {
                    unsigned a = static_cast<unsigned>(sub.fixed(width));
                    if (a == 0) { sub.align(); break; }
                    if (a == 1) throw Bad();
                    if (a == 2) { abbrevs.push_back(readAbbrev(sub)); continue; }
                    Record c = readRecord(sub, a, abbrevs);
                    if (sub.at > end) throw Bad();
                    if (c.code == 1) { strtab = opsToString(c, 0, end); haveStrtab = true; }
                }
            }
            r.at = end;
        }
    }

    void constRecord(const Record &c) {
        if (c.code == 1) {
            if (!c.ops.empty()) curConstType = c.ops[0];
            return;
        }
        Val v;
        if (c.code == 2) {
            if (typeIsInt.empty() || (curConstType < typeIsInt.size() && typeIsInt[curConstType])) {
                v.kind = Val::Int;
                v.v = 0;
            }
        } else if (c.code == 4 && !c.ops.empty()) {
            v.kind = Val::Int;
            v.v = decodeSVBR(c.ops[0]);
        }
        values.push_back(v);
    }

    void mdRecord(const Record &c, uint64_t end) {
        switch (c.code) {
            case 4:  pendingName = opsToString(c, 0, end); return;
            case 10: {
                auto &dst = namedMd[pendingName];
                dst.insert(dst.end(), c.ops.begin(), c.ops.end());
                pendingName.clear();
                return;
            }
            case 6: case 11: case 36: case 38: case 39:
                return;
            case 35: {
                if (c.ops.size() < 2) throw Bad();
                uint64_t count = c.ops[0], strOff = c.ops[1];
                std::string_view blob = checkBlob(c, end);
                if (strOff > blob.size() || count > (strOff * 8) / 6) throw Bad();
                Bits lr{reinterpret_cast<const uint8_t *>(blob.data()), strOff * 8, 0};
                size_t pos = static_cast<size_t>(strOff);
                for (uint64_t i = 0; i < count; i++) {
                    uint64_t sl = lr.vbr(6);
                    if (sl > blob.size() - pos) throw Bad();
                    MD m;
                    m.kind = MD::String;
                    m.s.assign(blob.data() + pos, static_cast<size_t>(sl));
                    pos += static_cast<size_t>(sl);
                    mds.push_back(std::move(m));
                }
                return;
            }
            case 1: {
                MD m; m.kind = MD::String; m.s = opsToString(c, 0, end);
                mds.push_back(std::move(m));
                return;
            }
            case 2: {
                if (c.ops.size() < 2) throw Bad();
                MD m; m.kind = MD::Value; m.valId = c.ops[1];
                mds.push_back(std::move(m));
                return;
            }
            case 3: case 5: {
                MD m; m.kind = MD::Node; m.ops = c.ops;
                mds.push_back(std::move(m));
                return;
            }
            default:
                mds.push_back(MD{});
                return;
        }
    }

    void block(Bits &r, unsigned id, unsigned width, uint64_t end, int depth) {
        if (depth > 8 || width < 2 || width > 32) throw Bad();
        std::vector<Abbrev> abbrevs;
        if (auto it = info.find(id); it != info.end()) abbrevs = it->second;
        int64_t about = -1;
        while (r.at < end) {
            unsigned a = static_cast<unsigned>(r.fixed(width));
            if (a == 0) { r.align(); if (r.at != end) throw Bad(); return; }
            if (a == 1) { sub(r, id, depth); continue; }
            if (a == 2) {
                Abbrev x = readAbbrev(r);
                if (id == 0) { if (about >= 0) info[static_cast<uint64_t>(about)].push_back(std::move(x)); }
                else abbrevs.push_back(std::move(x));
                continue;
            }
            Record c = readRecord(r, a, abbrevs);
            if (r.at > end) throw Bad();
            if (id == 0) {
                if (c.code == 1 && !c.ops.empty()) about = static_cast<int64_t>(c.ops[0]);
            } else if (id == 17) {
                if (c.code != 1 && c.code != 19) typeIsInt.push_back(c.code == 7);
            } else if (id == 8) {
                if (c.code == 1 && !c.ops.empty()) {
                    version = c.ops[0];
                } else if (c.code == 8) {
                    bool useStr = haveStrtab || version >= 2;
                    Func f; f.valId = values.size();
                    if (useStr) {
                        if (c.ops.size() < 2) throw Bad();
                        f.off = c.ops[0]; f.sz = c.ops[1];
                    }
                    funcs.push_back(f);
                    values.push_back({Val::Func, static_cast<int64_t>(funcs.size() - 1)});
                } else if (c.code == 7 || c.code == 9 || c.code == 14 || c.code == 18) {
                    values.push_back({});
                }
            } else if (id == 11) {
                constRecord(c);
            } else if (id == 14) {
                if (c.code == 1 || c.code == 3) {
                    size_t s = c.code == 1 ? 1 : 2;
                    if (c.ops.size() >= s) valNames[c.ops[0]] = opsToString(c, s, end);
                }
            } else if (id == 15) {
                mdRecord(c, end);
            }
        }
        throw Bad();
    }

    void sub(Bits &r, unsigned in, int depth) {
        unsigned id = static_cast<unsigned>(r.vbr(8));
        unsigned width = static_cast<unsigned>(r.vbr(4));
        r.align();
        uint64_t words = r.fixed(32);
        if (words > (r.n - r.at) / 32) throw Bad();
        uint64_t end = r.at + words * 32;
        bool want = id == 0 || id == 8 || (in == 8 && (id == 17 || id == 11 || id == 14 || id == 15));
        if (!want) { r.at = end; return; }
        Bits subBits{r.p, end, r.at};
        block(subBits, id, width, end, depth + 1);
        r.at = end;
    }

    void walk() {
        Bits r{p, static_cast<uint64_t>(len) * 8, 32};
        while (r.at + 64 <= r.n) {
            if (r.fixed(2) != 1) return;
            sub(r, 99, 0);
        }
    }

    std::string funcName(size_t idx) const {
        if (idx >= funcs.size()) return {};
        const Func &f = funcs[idx];
        if (haveStrtab || version >= 2)
            return (f.off <= strtab.size() && f.sz <= strtab.size() - f.off) ? strtab.substr(static_cast<size_t>(f.off), static_cast<size_t>(f.sz)) : std::string{};
        auto it = valNames.find(f.valId);
        return it != valNames.end() ? it->second : std::string{};
    }

    bool mdStr(uint64_t ref, std::string &out) const {
        if (ref == 0 || ref - 1 >= mds.size()) return false;
        const MD &m = mds[static_cast<size_t>(ref - 1)];
        if (m.kind != MD::String) return false;
        out = m.s;
        return true;
    }

    bool mdInt(uint64_t ref, int64_t &out) const {
        if (ref == 0 || ref - 1 >= mds.size()) return false;
        const MD &m = mds[static_cast<size_t>(ref - 1)];
        if (m.kind != MD::Value || m.valId >= values.size()) return false;
        const Val &v = values[static_cast<size_t>(m.valId)];
        if (v.kind != Val::Int) return false;
        out = v.v;
        return true;
    }

    bool mdNode(uint64_t ref, uint64_t &outId) const {
        if (ref == 0 || ref - 1 >= mds.size()) return false;
        if (mds[static_cast<size_t>(ref - 1)].kind != MD::Node) return false;
        outId = ref - 1;
        return true;
    }

    bool mdFunc(uint64_t ref, std::string &outName) const {
        if (ref == 0 || ref - 1 >= mds.size()) return false;
        const MD &m = mds[static_cast<size_t>(ref - 1)];
        if (m.kind != MD::Value || m.valId >= values.size()) return false;
        const Val &v = values[static_cast<size_t>(m.valId)];
        if (v.kind != Val::Func || v.v < 0) return false;
        outName = funcName(static_cast<size_t>(v.v));
        return true;
    }

    void parseStruct(uint64_t nodeId, std::vector<Member> &out, std::unordered_set<uint64_t> &vis, int depth) const {
        if (depth >= 16 || nodeId >= mds.size() || mds[static_cast<size_t>(nodeId)].kind != MD::Node) return;
        if (!vis.insert(nodeId).second) return;
        const auto &ops = mds[static_cast<size_t>(nodeId)].ops;
        uint64_t pendingNested = UINT64_MAX;
        for (size_t i = 0; i < ops.size();) {
            std::string s; uint64_t nid = 0;
            if (mdStr(ops[i], s) && s == "air.struct_type_info" && i + 1 < ops.size() && mdNode(ops[i + 1], nid)) {
                pendingNested = nid;
                i += 2;
                continue;
            }
            int64_t off = 0, sz = 0, arr = 0;
            std::string tname, mname;
            if (i + 4 < ops.size() && mdInt(ops[i], off) && mdInt(ops[i + 1], sz) && mdInt(ops[i + 2], arr) &&
                mdStr(ops[i + 3], tname) && mdStr(ops[i + 4], mname)) {
                Member m;
                m.offset = off >= 0 ? static_cast<uint64_t>(off) : 0;
                m.size = sz >= 0 ? static_cast<uint64_t>(sz) : 0;
                m.arrayLength = arr >= 0 ? static_cast<uint64_t>(arr) : 0;
                m.typeName = std::move(tname);
                m.name = std::move(mname);
                if (pendingNested != UINT64_MAX) {
                    parseStruct(pendingNested, m.members, vis, depth + 1);
                    pendingNested = UINT64_MAX;
                }
                m.dataType = m.arrayLength > 0 ? DataType::Array : (!m.members.empty() ? DataType::Struct : parseDataType(m.typeName));
                out.push_back(std::move(m));
                i += 5;
                continue;
            }
            i++;
        }
        if (pendingNested != UINT64_MAX && !out.empty() && out.back().members.empty()) {
            parseStruct(pendingNested, out.back().members, vis, depth + 1);
            if (!out.back().members.empty() && out.back().arrayLength == 0) out.back().dataType = DataType::Struct;
        }
        vis.erase(nodeId);
    }

    void parseArg(uint64_t nodeId, std::vector<Arg> &out) const {
        if (nodeId >= mds.size() || mds[static_cast<size_t>(nodeId)].kind != MD::Node) return;
        const auto &ops = mds[static_cast<size_t>(nodeId)].ops;
        Arg arg;
        bool hasKind = false, hasAccess = false, hasBufSize = false, hasStruct = false;
        ArgKind kind = ArgKind::Buffer;
        uint64_t bufSize = 0, typeSize = 0, structNode = 0;
        int64_t addrSpace = -1;
        for (size_t i = 0; i < ops.size(); i++) {
            std::string s;
            if (!mdStr(ops[i], s)) continue;
            if (s == "air.buffer") { hasKind = true; kind = ArgKind::Buffer; }
            else if (s == "air.texture") { hasKind = true; kind = ArgKind::Texture; }
            else if (s == "air.sampler") { hasKind = true; kind = ArgKind::Sampler; }
            else if (s == "air.threadgroup_memory") { hasKind = true; kind = ArgKind::Threadgroup; }
            else if (s == "air.arg_unused") { arg.active = false; }
            else if (s == "air.read" || s == "air.sample") { arg.access = Access::ReadOnly; hasAccess = true; }
            else if (s == "air.write") { arg.access = Access::WriteOnly; hasAccess = true; }
            else if (s == "air.read_write") { arg.access = Access::ReadWrite; hasAccess = true; }
            else if (s == "air.location_index") {
                int64_t v = 0;
                if (i + 1 < ops.size() && mdInt(ops[i + 1], v) && v >= 0) { arg.index = static_cast<uint64_t>(v); i++; }
                if (i + 1 < ops.size() && mdInt(ops[i + 1], v) && v > 0) { arg.count = static_cast<uint64_t>(v); i++; }
            } else if (s == "air.buffer_size") {
                int64_t v = 0;
                if (i + 1 < ops.size() && mdInt(ops[i + 1], v) && v >= 0) { bufSize = static_cast<uint64_t>(v); hasBufSize = true; i++; }
            } else if (s == "air.arg_type_size") {
                int64_t v = 0;
                if (i + 1 < ops.size() && mdInt(ops[i + 1], v) && v >= 0) { typeSize = static_cast<uint64_t>(v); i++; }
            } else if (s == "air.arg_type_align_size") {
                int64_t v = 0;
                if (i + 1 < ops.size() && mdInt(ops[i + 1], v) && v >= 0) { arg.alignment = static_cast<uint64_t>(v); i++; }
            } else if (s == "air.address_space") {
                int64_t v = 0;
                if (i + 1 < ops.size() && mdInt(ops[i + 1], v)) { addrSpace = v; i++; }
            } else if (s == "air.arg_name") {
                std::string v;
                if (i + 1 < ops.size() && mdStr(ops[i + 1], v)) { arg.name = std::move(v); i++; }
            } else if (s == "air.arg_type_name") {
                std::string v;
                if (i + 1 < ops.size() && mdStr(ops[i + 1], v)) { arg.typeName = std::move(v); i++; }
            } else if (s == "air.struct_type_info") {
                uint64_t nid = 0;
                if (i + 1 < ops.size() && mdNode(ops[i + 1], nid)) { structNode = nid; hasStruct = true; i++; }
            }
        }
        if (!hasKind) return;
        if (kind == ArgKind::Buffer && addrSpace == 3) kind = ArgKind::Threadgroup;
        arg.kind = kind;
        arg.dataSize = (hasBufSize && bufSize > 0) ? bufSize : typeSize;
        if (arg.kind == ArgKind::Texture) {
            parseTextureType(arg.typeName, arg.textureType, arg.textureDataType, arg.isDepth, arg.access, hasAccess);
        } else if (arg.kind == ArgKind::Buffer) {
            if (hasStruct) {
                std::unordered_set<uint64_t> vis;
                parseStruct(structNode, arg.members, vis, 0);
            }
            arg.dataType = !arg.members.empty() ? DataType::Struct : parseDataType(arg.typeName);
        } else if (arg.kind == ArgKind::Sampler) {
            arg.dataType = DataType::Sampler;
        }
        out.push_back(std::move(arg));
    }

    Result extract(std::string_view wantName) {
        scanStrtab();
        walk();
        struct Entry { Stage stage; std::string name; uint64_t inputsRef; };
        std::vector<Entry> entries;
        static constexpr std::pair<const char *, Stage> kStages[] = {
            {"air.vertex", Stage::Vertex}, {"air.fragment", Stage::Fragment},
            {"air.kernel", Stage::Kernel}, {"air.object", Stage::Object}, {"air.mesh", Stage::Mesh},
        };
        for (auto [tag, st] : kStages) {
            auto it = namedMd.find(tag);
            if (it == namedMd.end()) continue;
            for (uint64_t id : it->second) {
                if (id >= mds.size() || mds[static_cast<size_t>(id)].kind != MD::Node) continue;
                const auto &eops = mds[static_cast<size_t>(id)].ops;
                if (eops.size() < 3) continue;
                std::string fn;
                if (!mdFunc(eops[0], fn)) continue;
                entries.push_back({st, std::move(fn), eops[2]});
            }
        }
        const Entry *picked = nullptr;
        if (!wantName.empty()) {
            for (const auto &e : entries) if (e.name == wantName) { picked = &e; break; }
        } else if (entries.size() == 1) {
            picked = &entries[0];
        }
        if (!picked) return {};
        Result res;
        res.ok = true;
        res.stage = picked->stage;
        res.functionName = picked->name;
        uint64_t inId = 0;
        if (mdNode(picked->inputsRef, inId)) {
            for (uint64_t aref : mds[static_cast<size_t>(inId)].ops) {
                uint64_t aid = 0;
                if (mdNode(aref, aid)) parseArg(aid, res.args);
            }
        }
        return res;
    }
};

} // namespace detail

inline Result parse(const uint8_t *data, size_t size, std::string_view fnName = {}) noexcept {
    try {
        if (!data || size < 8 || size > (std::numeric_limits<uint64_t>::max() / 8) - 64) return {};
        if (size >= 20 && std::memcmp(data, "\xde\xc0\x17\x0b", 4) == 0) {
            uint32_t off = 0, bcSize = 0;
            std::memcpy(&off, data + 8, 4);
            std::memcpy(&bcSize, data + 12, 4);
            if (off < 16 || off > size || bcSize > size - off || bcSize < 8 || (bcSize & 3u)) return {};
            data += off;
            size = bcSize;
        }
        if (size < 8 || (size & 3u) || std::memcmp(data, "BC\xc0\xde", 4) != 0) return {};
        detail::Parser parser;
        parser.p = data;
        parser.len = size;
        return parser.extract(fnName);
    } catch (...) {
        return {};
    }
}

} // namespace blade_pipeline

#ifdef __OBJC__

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

@class BladeStructType;
@class BladeArrayType;
@class BladePointerType;

@interface BladeStructMember : MTLStructMember {
@public
    NSString *_name;
    NSUInteger _offset;
    MTLDataType _dataType;
    BladeStructType *_structType;
    BladeArrayType *_arrayType;
}
@end

@interface BladeStructType : MTLStructType {
@public
    NSArray<MTLStructMember *> *_members;
}
@end

@interface BladeArrayType : MTLArrayType {
@public
    MTLDataType _elementType;
    NSUInteger _arrayLength;
    NSUInteger _stride;
    BladeStructType *_elementStructType;
}
@end

@interface BladePointerType : MTLPointerType {
@public
    MTLDataType _elementType;
    MTLBindingAccess _access;
    NSUInteger _alignment;
    NSUInteger _dataSize;
    BladeStructType *_elementStructType;
}
@end

@interface BladeArgument : MTLArgument {
@public
    NSString *_name;
    MTLArgumentType _type;
    MTLArgumentAccess _access;
    NSUInteger _index;
    BOOL _active;
    NSUInteger _bufferAlignment;
    NSUInteger _bufferDataSize;
    MTLDataType _bufferDataType;
    BladeStructType *_bufferStructType;
    BladePointerType *_bufferPointerType;
    NSUInteger _tgAlignment;
    NSUInteger _tgDataSize;
    MTLTextureType _textureType;
    MTLDataType _textureDataType;
    BOOL _isDepthTexture;
    NSUInteger _arrayLength;
}
@end

@interface BladeBinding : NSObject <MTLBinding> {
@public
    NSString *_name;
    MTLBindingType _type;
    MTLBindingAccess _access;
    NSUInteger _index;
    BOOL _used;
    BOOL _argument;
}
@end

@interface BladeBufferBinding : BladeBinding <MTLBufferBinding> {
@public
    NSUInteger _bufferAlignment;
    NSUInteger _bufferDataSize;
    MTLDataType _bufferDataType;
    BladeStructType *_bufferStructType;
    BladePointerType *_bufferPointerType;
}
@end

@interface BladeTextureBinding : BladeBinding <MTLTextureBinding> {
@public
    MTLTextureType _textureType;
    MTLDataType _textureDataType;
    BOOL _isDepthTexture;
    NSUInteger _arrayLength;
}
@end

@interface BladeThreadgroupBinding : BladeBinding <MTLThreadgroupBinding> {
@public
    NSUInteger _tgAlignment;
    NSUInteger _tgDataSize;
}
@end

@interface BladeRenderReflection : MTLRenderPipelineReflection {
@public
    NSArray<MTLArgument *> *_vertexArguments;
    NSArray<MTLArgument *> *_fragmentArguments;
    NSArray<id<MTLBinding>> *_vertexBindings;
    NSArray<id<MTLBinding>> *_fragmentBindings;
}
@end

@interface BladeComputeReflection : MTLComputePipelineReflection {
@public
    NSArray<MTLArgument *> *_arguments;
    NSArray<id<MTLBinding>> *_bindings;
}
@end

#ifndef BLADE_PIPELINE_NO_OBJC_IMPL

@implementation BladeStructMember
- (NSString *)name { return _name; }
- (NSUInteger)offset { return _offset; }
- (MTLDataType)dataType { return _dataType; }
- (MTLStructType *)structType { return _structType; }
- (MTLArrayType *)arrayType { return _arrayType; }
- (MTLTextureReferenceType *)textureReferenceType { return nil; }
- (MTLPointerType *)pointerType { return nil; }
- (NSUInteger)argumentIndex { return 0; }
- (NSString *)description { return [NSString stringWithFormat:@"<BladeStructMember %@ +%lu>", _name, (unsigned long)_offset]; }
@end

@implementation BladeStructType
- (MTLDataType)dataType { return MTLDataTypeStruct; }
- (NSArray<MTLStructMember *> *)members { return _members; }
- (MTLStructMember *)memberByName:(NSString *)name {
    for (MTLStructMember *m in _members) if ([m.name isEqualToString:name]) return m;
    return nil;
}
- (NSString *)description { return [NSString stringWithFormat:@"<BladeStructType members=%lu>", (unsigned long)_members.count]; }
@end

@implementation BladeArrayType
- (MTLDataType)dataType { return MTLDataTypeArray; }
- (MTLDataType)elementType { return _elementType; }
- (NSUInteger)arrayLength { return _arrayLength; }
- (NSUInteger)stride { return _stride; }
- (NSUInteger)argumentIndexStride { return 0; }
- (MTLStructType *)elementStructType { return _elementStructType; }
- (MTLArrayType *)elementArrayType { return nil; }
- (MTLTextureReferenceType *)elementTextureReferenceType { return nil; }
- (MTLPointerType *)elementPointerType { return nil; }
- (NSString *)description { return [NSString stringWithFormat:@"<BladeArrayType len=%lu stride=%lu>", (unsigned long)_arrayLength, (unsigned long)_stride]; }
@end

@implementation BladePointerType
- (MTLDataType)dataType { return MTLDataTypePointer; }
- (MTLDataType)elementType { return _elementType; }
- (MTLBindingAccess)access { return _access; }
- (NSUInteger)alignment { return _alignment; }
- (NSUInteger)dataSize { return _dataSize; }
- (BOOL)elementIsArgumentBuffer { return NO; }
- (MTLStructType *)elementStructType { return _elementStructType; }
- (MTLArrayType *)elementArrayType { return nil; }
- (NSString *)description { return [NSString stringWithFormat:@"<BladePointerType size=%lu align=%lu>", (unsigned long)_dataSize, (unsigned long)_alignment]; }
@end

@implementation BladeArgument
- (NSString *)name { return _name; }
- (MTLArgumentType)type { return _type; }
- (MTLArgumentAccess)access { return _access; }
- (NSUInteger)index { return _index; }
- (BOOL)isActive { return _active; }
- (NSUInteger)bufferAlignment { return _bufferAlignment; }
- (NSUInteger)bufferDataSize { return _bufferDataSize; }
- (MTLDataType)bufferDataType { return _bufferDataType; }
- (MTLStructType *)bufferStructType { return _bufferStructType; }
- (MTLPointerType *)bufferPointerType { return _bufferPointerType; }
- (NSUInteger)threadgroupMemoryAlignment { return _tgAlignment; }
- (NSUInteger)threadgroupMemoryDataSize { return _tgDataSize; }
- (MTLTextureType)textureType { return _textureType; }
- (MTLDataType)textureDataType { return _textureDataType; }
- (BOOL)isDepthTexture { return _isDepthTexture; }
- (NSUInteger)arrayLength { return _arrayLength; }
- (NSString *)description { return [NSString stringWithFormat:@"<BladeArgument %@ type=%lu idx=%lu active=%d>", _name, (unsigned long)_type, (unsigned long)_index, _active]; }
@end

@implementation BladeBinding
- (NSString *)name { return _name; }
- (MTLBindingType)type { return _type; }
- (MTLBindingAccess)access { return _access; }
- (NSUInteger)index { return _index; }
- (BOOL)isUsed { return _used; }
- (BOOL)isArgument { return _argument; }
- (NSString *)description { return [NSString stringWithFormat:@"<BladeBinding %@ type=%ld idx=%lu used=%d>", _name, (long)_type, (unsigned long)_index, _used]; }
@end

@implementation BladeBufferBinding
- (NSUInteger)bufferAlignment { return _bufferAlignment; }
- (NSUInteger)bufferDataSize { return _bufferDataSize; }
- (MTLDataType)bufferDataType { return _bufferDataType; }
- (MTLStructType *)bufferStructType { return _bufferStructType; }
- (MTLPointerType *)bufferPointerType { return _bufferPointerType; }
@end

@implementation BladeTextureBinding
- (MTLTextureType)textureType { return _textureType; }
- (MTLDataType)textureDataType { return _textureDataType; }
- (BOOL)isDepthTexture { return _isDepthTexture; }
- (NSUInteger)arrayLength { return _arrayLength; }
@end

@implementation BladeThreadgroupBinding
- (NSUInteger)threadgroupMemoryAlignment { return _tgAlignment; }
- (NSUInteger)threadgroupMemoryDataSize { return _tgDataSize; }
@end

@implementation BladeRenderReflection
- (NSArray<MTLArgument *> *)vertexArguments { return _vertexArguments; }
- (NSArray<MTLArgument *> *)fragmentArguments { return _fragmentArguments; }
- (NSArray<MTLArgument *> *)tileArguments { return @[]; }
- (NSArray<id<MTLBinding>> *)vertexBindings { return _vertexBindings; }
- (NSArray<id<MTLBinding>> *)fragmentBindings { return _fragmentBindings; }
- (NSArray<id<MTLBinding>> *)tileBindings { return @[]; }
- (NSArray<id<MTLBinding>> *)objectBindings { return @[]; }
- (NSArray<id<MTLBinding>> *)meshBindings { return @[]; }
- (NSString *)description { return [NSString stringWithFormat:@"<BladeRenderReflection v=%lu f=%lu>", (unsigned long)_vertexArguments.count, (unsigned long)_fragmentArguments.count]; }
@end

@implementation BladeComputeReflection
- (NSArray<MTLArgument *> *)arguments { return _arguments; }
- (NSArray<id<MTLBinding>> *)bindings { return _bindings; }
- (NSString *)description { return [NSString stringWithFormat:@"<BladeComputeReflection args=%lu>", (unsigned long)_arguments.count]; }
@end

#endif // BLADE_PIPELINE_NO_OBJC_IMPL

namespace blade_pipeline::objc_detail {

inline id allocRaw(Class cls) {
    static IMP fn = method_getImplementation(class_getClassMethod([NSObject class], @selector(allocWithZone:)));
    const void *raw = reinterpret_cast<const void *(*)(Class, SEL, struct _NSZone *)>(fn)(cls, @selector(allocWithZone:), nullptr);
    return CFBridgingRelease(raw);
}

inline NSString *toNS(const std::string &s) {
    NSString *r = [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding];
    return r ? r : @"";
}

inline MTLDataType toMTLDataType(DataType t) {
    switch (t) {
        case DataType::None: return MTLDataTypeNone;
        case DataType::Struct: return MTLDataTypeStruct;
        case DataType::Array: return MTLDataTypeArray;
        case DataType::Pointer: return MTLDataTypePointer;
        case DataType::Texture: return MTLDataTypeTexture;
        case DataType::Sampler: return MTLDataTypeSampler;
        case DataType::Float: return MTLDataTypeFloat;
        case DataType::Float2: return MTLDataTypeFloat2;
        case DataType::Float3: return MTLDataTypeFloat3;
        case DataType::Float4: return MTLDataTypeFloat4;
        case DataType::Float2x2: return MTLDataTypeFloat2x2;
        case DataType::Float2x3: return MTLDataTypeFloat2x3;
        case DataType::Float2x4: return MTLDataTypeFloat2x4;
        case DataType::Float3x2: return MTLDataTypeFloat3x2;
        case DataType::Float3x3: return MTLDataTypeFloat3x3;
        case DataType::Float3x4: return MTLDataTypeFloat3x4;
        case DataType::Float4x2: return MTLDataTypeFloat4x2;
        case DataType::Float4x3: return MTLDataTypeFloat4x3;
        case DataType::Float4x4: return MTLDataTypeFloat4x4;
        case DataType::Half: return MTLDataTypeHalf;
        case DataType::Half2: return MTLDataTypeHalf2;
        case DataType::Half3: return MTLDataTypeHalf3;
        case DataType::Half4: return MTLDataTypeHalf4;
        case DataType::Half2x2: return MTLDataTypeHalf2x2;
        case DataType::Half2x3: return MTLDataTypeHalf2x3;
        case DataType::Half2x4: return MTLDataTypeHalf2x4;
        case DataType::Half3x2: return MTLDataTypeHalf3x2;
        case DataType::Half3x3: return MTLDataTypeHalf3x3;
        case DataType::Half3x4: return MTLDataTypeHalf3x4;
        case DataType::Half4x2: return MTLDataTypeHalf4x2;
        case DataType::Half4x3: return MTLDataTypeHalf4x3;
        case DataType::Half4x4: return MTLDataTypeHalf4x4;
        case DataType::Int: return MTLDataTypeInt;
        case DataType::Int2: return MTLDataTypeInt2;
        case DataType::Int3: return MTLDataTypeInt3;
        case DataType::Int4: return MTLDataTypeInt4;
        case DataType::UInt: return MTLDataTypeUInt;
        case DataType::UInt2: return MTLDataTypeUInt2;
        case DataType::UInt3: return MTLDataTypeUInt3;
        case DataType::UInt4: return MTLDataTypeUInt4;
        case DataType::Short: return MTLDataTypeShort;
        case DataType::Short2: return MTLDataTypeShort2;
        case DataType::Short3: return MTLDataTypeShort3;
        case DataType::Short4: return MTLDataTypeShort4;
        case DataType::UShort: return MTLDataTypeUShort;
        case DataType::UShort2: return MTLDataTypeUShort2;
        case DataType::UShort3: return MTLDataTypeUShort3;
        case DataType::UShort4: return MTLDataTypeUShort4;
        case DataType::Char: return MTLDataTypeChar;
        case DataType::Char2: return MTLDataTypeChar2;
        case DataType::Char3: return MTLDataTypeChar3;
        case DataType::Char4: return MTLDataTypeChar4;
        case DataType::UChar: return MTLDataTypeUChar;
        case DataType::UChar2: return MTLDataTypeUChar2;
        case DataType::UChar3: return MTLDataTypeUChar3;
        case DataType::UChar4: return MTLDataTypeUChar4;
        case DataType::Bool: return MTLDataTypeBool;
        case DataType::Bool2: return MTLDataTypeBool2;
        case DataType::Bool3: return MTLDataTypeBool3;
        case DataType::Bool4: return MTLDataTypeBool4;
        case DataType::Long: return MTLDataTypeLong;
        case DataType::Long2: return MTLDataTypeLong2;
        case DataType::Long3: return MTLDataTypeLong3;
        case DataType::Long4: return MTLDataTypeLong4;
        case DataType::ULong: return MTLDataTypeULong;
        case DataType::ULong2: return MTLDataTypeULong2;
        case DataType::ULong3: return MTLDataTypeULong3;
        case DataType::ULong4: return MTLDataTypeULong4;
        case DataType::BFloat: return MTLDataTypeBFloat;
        case DataType::BFloat2: return MTLDataTypeBFloat2;
        case DataType::BFloat3: return MTLDataTypeBFloat3;
        case DataType::BFloat4: return MTLDataTypeBFloat4;
    }
    return MTLDataTypeNone;
}

inline MTLTextureType toMTLTextureType(TextureType t) {
    switch (t) {
        case TextureType::Tex1D: return MTLTextureType1D;
        case TextureType::Tex1DArray: return MTLTextureType1DArray;
        case TextureType::Tex2D: return MTLTextureType2D;
        case TextureType::Tex2DArray: return MTLTextureType2DArray;
        case TextureType::Tex2DMS: return MTLTextureType2DMultisample;
        case TextureType::Cube: return MTLTextureTypeCube;
        case TextureType::CubeArray: return MTLTextureTypeCubeArray;
        case TextureType::Tex3D: return MTLTextureType3D;
        case TextureType::Tex2DMSArray: return MTLTextureType2DMultisampleArray;
        case TextureType::TextureBuffer: return MTLTextureTypeTextureBuffer;
        case TextureType::None: return MTLTextureType2D;
    }
    return MTLTextureType2D;
}

inline MTLBindingAccess toMTLAccess(Access a) {
    switch (a) {
        case Access::ReadOnly: return MTLBindingAccessReadOnly;
        case Access::ReadWrite: return MTLBindingAccessReadWrite;
        case Access::WriteOnly: return MTLBindingAccessWriteOnly;
    }
    return MTLBindingAccessReadOnly;
}

inline MTLArgumentType toMTLArgType(ArgKind k) {
    switch (k) {
        case ArgKind::Buffer: return MTLArgumentTypeBuffer;
        case ArgKind::Texture: return MTLArgumentTypeTexture;
        case ArgKind::Sampler: return MTLArgumentTypeSampler;
        case ArgKind::Threadgroup: return MTLArgumentTypeThreadgroupMemory;
    }
    return MTLArgumentTypeBuffer;
}

inline MTLBindingType toMTLBindingType(ArgKind k) {
    switch (k) {
        case ArgKind::Buffer: return MTLBindingTypeBuffer;
        case ArgKind::Texture: return MTLBindingTypeTexture;
        case ArgKind::Sampler: return MTLBindingTypeSampler;
        case ArgKind::Threadgroup: return MTLBindingTypeThreadgroupMemory;
    }
    return MTLBindingTypeBuffer;
}

inline BladeStructType *buildStruct(const std::vector<Member> &members, int depth) {
    if (depth >= 16 || members.empty()) return nil;
    NSMutableArray<MTLStructMember *> *arr = [NSMutableArray arrayWithCapacity:members.size()];
    for (const Member &m : members) {
        BladeStructMember *sm = allocRaw([BladeStructMember class]);
        sm->_name = toNS(m.name);
        sm->_offset = static_cast<NSUInteger>(m.offset);
        if (m.arrayLength > 0) {
            sm->_dataType = MTLDataTypeArray;
            BladeArrayType *at = allocRaw([BladeArrayType class]);
            at->_arrayLength = static_cast<NSUInteger>(m.arrayLength);
            uint32_t es = detail::approxTypeSize(m.typeName);
            uint64_t stride = m.size;
            if (es > 0 && m.size == static_cast<uint64_t>(es) * m.arrayLength) stride = es;
            else if (es > 0 && m.size == es) stride = es;
            else if (m.size >= m.arrayLength && m.size % m.arrayLength == 0) stride = m.size / m.arrayLength;
            at->_stride = static_cast<NSUInteger>(stride);
            if (!m.members.empty()) {
                at->_elementType = MTLDataTypeStruct;
                at->_elementStructType = buildStruct(m.members, depth + 1);
            } else {
                at->_elementType = toMTLDataType(detail::parseDataType(m.typeName));
            }
            sm->_arrayType = at;
        } else if (!m.members.empty()) {
            sm->_dataType = MTLDataTypeStruct;
            sm->_structType = buildStruct(m.members, depth + 1);
        } else {
            sm->_dataType = toMTLDataType(m.dataType);
        }
        [arr addObject:sm];
    }
    BladeStructType *st = allocRaw([BladeStructType class]);
    st->_members = [arr copy];
    return st;
}

inline void buildArrays(const std::vector<Arg> &src, NSArray<MTLArgument *> * __strong *outArgs, NSArray<id<MTLBinding>> * __strong *outBindings) {
    NSMutableArray<MTLArgument *> *margs = [NSMutableArray arrayWithCapacity:src.size()];
    NSMutableArray<id<MTLBinding>> *mbinds = [NSMutableArray arrayWithCapacity:src.size()];
    for (const Arg &a : src) {
        NSString *name = toNS(a.name);
        MTLBindingAccess acc = toMTLAccess(a.access);
        BladeStructType *st = (a.kind == ArgKind::Buffer && !a.members.empty()) ? buildStruct(a.members, 0) : nil;
        BladePointerType *pt = nil;
        if (a.kind == ArgKind::Buffer) {
            pt = allocRaw([BladePointerType class]);
            pt->_elementType = toMTLDataType(a.dataType);
            pt->_access = acc;
            pt->_alignment = static_cast<NSUInteger>(a.alignment);
            pt->_dataSize = static_cast<NSUInteger>(a.dataSize);
            pt->_elementStructType = st;
        }
        BladeArgument *arg = allocRaw([BladeArgument class]);
        arg->_name = name;
        arg->_type = toMTLArgType(a.kind);
        arg->_access = static_cast<MTLArgumentAccess>(acc);
        arg->_index = static_cast<NSUInteger>(a.index);
        arg->_active = a.active ? YES : NO;
        arg->_arrayLength = static_cast<NSUInteger>(a.count ? a.count : 1);
        if (a.kind == ArgKind::Buffer) {
            arg->_bufferAlignment = static_cast<NSUInteger>(a.alignment);
            arg->_bufferDataSize = static_cast<NSUInteger>(a.dataSize);
            arg->_bufferDataType = toMTLDataType(a.dataType);
            arg->_bufferStructType = st;
            arg->_bufferPointerType = pt;
        } else if (a.kind == ArgKind::Texture) {
            arg->_textureType = toMTLTextureType(a.textureType);
            arg->_textureDataType = toMTLDataType(a.textureDataType);
            arg->_isDepthTexture = a.isDepth ? YES : NO;
        } else if (a.kind == ArgKind::Threadgroup) {
            arg->_tgAlignment = static_cast<NSUInteger>(a.alignment);
            arg->_tgDataSize = static_cast<NSUInteger>(a.dataSize);
        }
        [margs addObject:arg];

        BladeBinding *bind = nil;
        if (a.kind == ArgKind::Buffer) {
            BladeBufferBinding *bb = allocRaw([BladeBufferBinding class]);
            bb->_bufferAlignment = arg->_bufferAlignment;
            bb->_bufferDataSize = arg->_bufferDataSize;
            bb->_bufferDataType = arg->_bufferDataType;
            bb->_bufferStructType = st;
            bb->_bufferPointerType = pt;
            bind = bb;
        } else if (a.kind == ArgKind::Texture) {
            BladeTextureBinding *tb = allocRaw([BladeTextureBinding class]);
            tb->_textureType = arg->_textureType;
            tb->_textureDataType = arg->_textureDataType;
            tb->_isDepthTexture = arg->_isDepthTexture;
            tb->_arrayLength = arg->_arrayLength;
            bind = tb;
        } else if (a.kind == ArgKind::Threadgroup) {
            BladeThreadgroupBinding *tgb = allocRaw([BladeThreadgroupBinding class]);
            tgb->_tgAlignment = arg->_tgAlignment;
            tgb->_tgDataSize = arg->_tgDataSize;
            bind = tgb;
        } else {
            bind = allocRaw([BladeBinding class]);
        }
        bind->_name = name;
        bind->_type = toMTLBindingType(a.kind);
        bind->_access = acc;
        bind->_index = arg->_index;
        bind->_used = arg->_active;
        bind->_argument = YES;
        [mbinds addObject:bind];
    }
    *outArgs = [margs copy];
    *outBindings = [mbinds copy];
}

inline std::vector<Arg> parseNSData(NSData *data, NSString *name) {
    if (!data || data.length == 0) return {};
    const char *cs = name ? name.UTF8String : nullptr;
    Result r = parse(static_cast<const uint8_t *>(data.bytes), data.length, cs ? std::string_view(cs) : std::string_view{});
    if (!r.ok) r = parse(static_cast<const uint8_t *>(data.bytes), data.length);      // a finished function may have another name
    return r.ok ? std::move(r.args) : std::vector<Arg>{};
}

} // namespace blade_pipeline::objc_detail

inline MTLRenderPipelineReflection *bladeRenderFacts(NSData *vertex, NSString *vertexName,
                                                     NSData *fragment, NSString *fragmentName,
                                                     MTLVertexDescriptor *vd) {
    std::vector<blade_pipeline::Arg> vargs = blade_pipeline::objc_detail::parseNSData(vertex, vertexName);
    if (vd) {
        bool seen[31] = {};
        for (const auto &a : vargs)
            if (a.kind == blade_pipeline::ArgKind::Buffer && a.index < 31) seen[a.index] = true;
        bool want[31] = {};
        for (NSUInteger i = 0; i < 31; i++) {
            MTLVertexAttributeDescriptor *attr = vd.attributes[i];
            if (attr && attr.format != MTLVertexFormatInvalid && attr.bufferIndex < 31 && !seen[attr.bufferIndex])
                want[attr.bufferIndex] = true;
        }
        for (NSUInteger i = 0; i < 31; i++) {
            if (!want[i]) continue;
            MTLVertexBufferLayoutDescriptor *lay = vd.layouts[i];
            blade_pipeline::Arg a;
            a.kind = blade_pipeline::ArgKind::Buffer;
            a.index = i;
            a.count = 1;
            a.name = "vertexBuffer." + std::to_string(i);
            a.active = true;
            a.access = blade_pipeline::Access::ReadOnly;
            a.dataSize = lay ? lay.stride : 0;
            a.alignment = 1;
            vargs.push_back(std::move(a));
        }
    }
    std::vector<blade_pipeline::Arg> fargs = blade_pipeline::objc_detail::parseNSData(fragment, fragmentName);
    BladeRenderReflection *refl = blade_pipeline::objc_detail::allocRaw([BladeRenderReflection class]);
    NSArray<MTLArgument *> *va = @[], *fa = @[];
    NSArray<id<MTLBinding>> *vb = @[], *fb = @[];
    blade_pipeline::objc_detail::buildArrays(vargs, &va, &vb);
    blade_pipeline::objc_detail::buildArrays(fargs, &fa, &fb);
    refl->_vertexArguments = va;
    refl->_fragmentArguments = fa;
    refl->_vertexBindings = vb;
    refl->_fragmentBindings = fb;
    return refl;
}

inline MTLComputePipelineReflection *bladeComputeFacts(NSData *compute, NSString *name) {
    if (!compute || compute.length == 0) return nil;
    const char *cs = name ? name.UTF8String : nullptr;
    blade_pipeline::Result r = blade_pipeline::parse(static_cast<const uint8_t *>(compute.bytes), compute.length,
                                                     cs ? std::string_view(cs) : std::string_view{});
    if (!r.ok) r = blade_pipeline::parse(static_cast<const uint8_t *>(compute.bytes), compute.length);
    if (!r.ok) return nil;
    BladeComputeReflection *refl = blade_pipeline::objc_detail::allocRaw([BladeComputeReflection class]);
    NSArray<MTLArgument *> *args = @[];
    NSArray<id<MTLBinding>> *binds = @[];
    blade_pipeline::objc_detail::buildArrays(r.args, &args, &binds);
    refl->_arguments = args;
    refl->_bindings = binds;
    return refl;
}

#pragma clang diagnostic pop

#endif // __OBJC__

// SPDX-License-Identifier: GPL-2.0-only
// What a Metal function that others call ([[stitchable]], [[visible]]) takes and returns. Core Image asks for it when it is given
// a filter as text. Apple's framework gets the answer from its compiler service, which wants Apple's kind of GPU plug-in; the same
// facts are in the compiled library: record RFLT of the function points into the list RLST, at a FlatBuffer marked AIRR. Its
// layout was read from 41 small test functions (2026-12-22). A library can come from anywhere, so every step is checked.
// The first part is plain C++; the second builds Apple's own objects (Objective-C).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

namespace blade_facts {

enum Kind : uint16_t {
	kArgument = 2, kFunction = 4,
	kBool = 0x1002, kChar, kUChar, kShort, kUShort, kInt, kUInt, kLong, kULong, kHalf = 0x100d, kFloat = 0x100e,
	kVector = 0x1011, kMatrix = 0x1013, kPointer = 0x1015, kReference = 0x1016, kMember = 0x101b, kStruct = 0x101c,
	kArray = 0x2000, kTexture = 0x2004, kSampler = 0x2012,
};

struct Bytes {
	const uint8_t *p = nullptr;
	size_t n = 0;
	bool has(size_t at, size_t size) const { return at <= n && size <= n - at; }
	bool u16(size_t at, uint16_t *v) const { return has(at, 2) && (memcpy(v, p + at, 2), true); }
	bool u32(size_t at, uint32_t *v) const { return has(at, 4) && (memcpy(v, p + at, 4), true); }
	bool u64(size_t at, uint64_t *v) const { return has(at, 8) && (memcpy(v, p + at, 8), true); }
	bool follow(size_t at, size_t *to) const {
		uint32_t d = 0;
		if (!u32(at, &d) || d == 0 || !has(at, d)) return false;
		*to = at + d;
		return true;
	}
};

struct Table {
	Bytes b;
	size_t at = 0, fields = 0;
	uint16_t bytes = 0, size = 0;
	bool open(const Bytes &from, size_t where) {
		int32_t back = 0;
		uint32_t raw = 0;
		b = from;
		at = where;
		if (!b.u32(at, &raw)) return false;
		memcpy(&back, &raw, 4);
		const int64_t v = (int64_t)at - back;
		if (v < 0 || (uint64_t)v > b.n) return false;
		fields = (size_t)v;
		return b.u16(fields, &bytes) && b.u16(fields + 2, &size) && bytes >= 4 && !(bytes & 1) && b.has(fields, bytes) && size >= 4 &&
		    b.has(at, size);
	}
	// Where field i is; 0: left out, so its value is the default
	size_t field(unsigned i, size_t width) const {
		uint16_t o = 0;
		if (4 + 2 * (i + 1) > bytes || !b.u16(fields + 4 + 2 * i, &o) || o < 4 || o + width > size) return 0;
		return at + o;
	}
	uint32_t number(unsigned i) const {
		uint32_t v = 0;
		const size_t f = field(i, 4);
		return f && b.u32(f, &v) ? v : 0;
	}
	bool table(unsigned i, Table *out) const {
		size_t to = 0;
		const size_t f = field(i, 4);
		return f && b.follow(f, &to) && out->open(b, to);
	}
	bool text(unsigned i, std::string *out) const {
		size_t to = 0;
		uint32_t n = 0;
		const size_t f = field(i, 4);
		if (!f || !b.follow(f, &to) || !b.u32(to, &n) || n > 4096 || !b.has(to + 4, n)) return false;
		out->assign((const char *)b.p + to + 4, n);
		return true;
	}
	bool list(unsigned i, size_t *first, uint32_t *count) const {
		size_t to = 0;
		const size_t f = field(i, 4);
		if (!f || !b.follow(f, &to) || !b.u32(to, count) || *count > 4096 || !b.has(to + 4, *count * 4ul)) return false;
		*first = to + 4;
		return true;
	}
};

struct Facts {
	Bytes b;
	size_t nodes = 0;
	uint32_t count = 0;
	uint32_t returns = 0;                   // 0: nothing (node 0 is the function itself)
	std::vector<uint32_t> arguments;

	bool node(uint32_t i, uint16_t *kind, Table *what, bool *with) const {
		size_t to = 0;
		Table t;
		if (i >= count || !b.follow(nodes + 4ul * i, &to) || !t.open(b, to)) return false;
		const size_t k = t.field(0, 2);
		*kind = 0;
		if (k) b.u16(k, kind);
		*with = t.table(1, what);
		return true;
	}

	// The block of `name` in a whole library file.
	static Bytes block(const uint8_t *file, size_t length, const char *name) {
		const Bytes f = { file, length };
		uint64_t list = 0, listBytes = 0, reflections = 0, size = 0, mine = 0;
		uint32_t entries = 0;
		if (!f.has(0, 96) || memcmp(file, "MTLB", 4) || !f.u64(24, &list) || !f.u64(32, &listBytes) || !f.has(list, listBytes) || listBytes > length - 96 ||
		    !f.u32(list, &entries)) return {};
		bool found = false;
		size_t at = list + 4;
		for (uint32_t i = 0; i < entries; i++) {
			uint32_t n = 0;
			if (!f.u32(at, &n) || n < 8 || !f.has(at, n)) return {};
			const size_t end = at + n;
			bool named = false, placed = false;
			uint64_t where = 0;
			for (size_t t = at + 4; t + 4 <= end && memcmp(file + t, "ENDT", 4);) {
				uint16_t m = 0;
				if (!f.u16(t + 4, &m) || t + 6 + m > end) return {};
				const char *v = (const char *)file + t + 6;
				if (!memcmp(file + t, "NAME", 4)) named = strnlen(v, m) == strlen(name) && !memcmp(v, name, strlen(name));
				else if (!memcmp(file + t, "RFLT", 4) && m >= 8) { memcpy(&where, v, 8); placed = true; }
				t += 6ul + m;
			}
			if (named) {
				if (!placed) return {};
				mine = where;
				found = true;
				break;
			}
			at = end;
		}
		if (!found) return {};
		// The file's own records follow the list of functions (whose size leaves out its own first number).
		for (size_t t = list + listBytes + 4; f.has(t, 6) && memcmp(file + t, "ENDT", 4);) {
			uint16_t m = 0;
			f.u16(t + 4, &m);
			if (!f.has(t + 6, m)) return {};
			if (!memcmp(file + t, "RLST", 4) && m >= 16) { f.u64(t + 6, &reflections); f.u64(t + 14, &size); break; }
			t += 6ul + m;
		}
		uint32_t whole = 0;
		if (!reflections || !f.has(reflections, size) || mine > size || size - mine < 4 || !f.u32(reflections + mine, &whole) ||
		    whole < 4 || whole > size - mine) return {};     // its own four bytes included
		const size_t from = reflections + mine + 4, end = reflections + mine + whole;
		for (size_t m = from; m + 8 <= end && m < from + 64; m++)       // "RBUF", its size, filling, then the FlatBuffer
			if (!memcmp(file + m + 4, "AIRR", 4)) return { file + m, end - m };
		return {};
	}

	bool read(const Bytes &from) {
		size_t to = 0, first = 0;
		uint32_t n = 0;
		uint16_t kind = 0;
		bool with = false;
		Table root, function, shape;
		b = from;
		arguments.clear();
		if (!b.has(0, 8) || memcmp(b.p + 4, "AIRR", 4) || !b.follow(0, &to) || !root.open(b, to) || !root.list(1, &nodes, &count) ||
		    !node(0, &kind, &function, &with) || !with || kind != kFunction || !function.table(1, &shape)) return false;
		returns = shape.number(0);
		if (shape.list(1, &first, &n)) {
			for (uint32_t i = 0; i < n; i++) {
				uint32_t v = 0;
				b.u32(first + 4ul * i, &v);
				arguments.push_back(v);
			}
		}
		return true;
	}
};

}  // namespace blade_facts

#ifdef __OBJC__
#import <Metal/Metal.h>
#import <objc/message.h>
#import <objc/runtime.h>

@interface NSObject (BladeFacts)        // Apple's own classes, made by name
- (id)initWithDataType:(NSUInteger)type;
- (id)initWithMembers:(const id *)members count:(NSUInteger)count typeName:(NSString *)name;
- (id)initWithName:(NSString *)name offset:(NSUInteger)offset dataType:(NSUInteger)type pixelFormat:(NSUInteger)format
	aluType:(NSUInteger)alu indirectArgumentIndex:(NSUInteger)index render_target:(NSUInteger)target raster_order_group:(NSUInteger)group details:(id)details;
- (id)initWithName:(NSString *)name type:(NSUInteger)type access:(NSUInteger)access index:(NSUInteger)index active:(char)active
	arrayLength:(NSUInteger)length typeDescription:(id)description;
- (id)initWithElementType:(NSUInteger)type elementTypeDescription:(id)description access:(NSUInteger)access alignment:(NSUInteger)alignment
	dataSize:(NSUInteger)size elementIsIndirectArgumentBuffer:(char)indirect isConstantBuffer:(char)constant;
@end

namespace blade_facts {

// Metal's number for a basic type, a vector (columns 1) or a matrix; 0: none
static inline NSUInteger number(uint16_t kind, uint32_t columns, uint32_t rows) {
	if (columns > 1) {
		if (columns > 4 || rows < 2 || rows > 4) return 0;
		return kind == kFloat ? MTLDataTypeFloat2x2 + (columns - 2) * 3 + (rows - 2) :
		       kind == kHalf ? MTLDataTypeHalf2x2 + (columns - 2) * 3 + (rows - 2) : 0;
	}
	if (rows < 1 || rows > 4) return 0;
	NSUInteger one = 0;
	switch (kind) {
	case kBool: one = MTLDataTypeBool; break;
	case kChar: one = MTLDataTypeChar; break;
	case kUChar: one = MTLDataTypeUChar; break;
	case kShort: one = MTLDataTypeShort; break;
	case kUShort: one = MTLDataTypeUShort; break;
	case kInt: one = MTLDataTypeInt; break;
	case kUInt: one = MTLDataTypeUInt; break;
	case kLong: one = MTLDataTypeLong; break;
	case kULong: one = MTLDataTypeULong; break;
	case kHalf: one = MTLDataTypeHalf; break;
	case kFloat: one = MTLDataTypeFloat; break;
	default: return 0;
	}
	return one + rows - 1;
}

static inline NSString *string(const std::string &s) { return [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding] ?: @""; }

// Apple's MTLType for an entry. What it has no plain number for (pointers, arrays) says only which sort it is.
static id type(const Facts &f, uint32_t index, int depth = 0) {
	uint16_t kind = 0, inner = 0;
	Table t, e;
	bool with = false;
	NSUInteger n = 0;
	if (index == 0 || depth > 8 || !f.node(index, &kind, &t, &with)) return nil;
	if (kind == kStruct && with) {
		std::string name;
		size_t first = 0;
		uint32_t count = 0;
		t.text(3, &name);
		NSMutableArray *members = [NSMutableArray array];
		if (t.list(4, &first, &count) && count <= 256) {
			for (uint32_t i = 0; i < count; i++) {
				uint32_t at = 0;
				uint16_t is = 0;
				Table m;
				bool filled = false;
				std::string called;
				f.b.u32(first + 4ul * i, &at);
				if (!f.node(at, &is, &m, &filled) || is != kMember || !filled) return nil;
				m.text(3, &called);
				id what = type(f, m.number(2), depth + 1);
				const NSUInteger plain = what ? [(MTLType *)what dataType] : 0;
				id member = [[objc_getClass("MTLStructMemberInternal") alloc] initWithName:string(called) offset:m.number(0) dataType:plain
					pixelFormat:0 aluType:0 indirectArgumentIndex:0 render_target:0 raster_order_group:0
					details:plain == MTLDataTypeStruct ? what : nil];
				if (!member) return nil;
				[members addObject:member];
			}
		}
		std::vector<__unsafe_unretained id> all;
		for (id m in members) all.push_back(m);
		return [[objc_getClass("MTLStructTypeInternal") alloc] initWithMembers:(const id *)(void *)all.data() count:all.size() typeName:string(name)];
	}
	if (kind == kVector && with) {
		if (f.node(t.number(3), &inner, &e, &with)) n = number(inner, 1, t.number(4));
	} else if (kind == kMatrix && with) {
		if (f.node(t.number(3), &inner, &e, &with)) n = number(inner, t.number(4), t.number(5));
	} else if ((kind == kPointer || kind == kReference) && with) {
		id to = type(f, t.number(3), depth + 1);
		return to ? [[objc_getClass("MTLPointerTypeInternal") alloc] initWithElementType:[(MTLType *)to dataType] elementTypeDescription:to
			access:0 alignment:t.number(1) dataSize:0 elementIsIndirectArgumentBuffer:0 isConstantBuffer:0] : nil;
	} else if (kind == kArray) {
		n = MTLDataTypeArray;
	} else if (kind == kTexture) {
		n = MTLDataTypeTexture;
	} else if (kind == kSampler) {
		n = MTLDataTypeSampler;
	} else {
		n = number(kind, 1, 1);
	}
	return [[objc_getClass("MTLTypeInternal") alloc] initWithDataType:n];
}

// Apple's number for the sort of input, as its MTLStitchingReflectionDeserializer gives it (27.3.1). Core Image goes by it: with 0 it
// left the destination out of its plan, and the pieces did not fit together.
static inline NSUInteger sort(id type) {
	switch ([(MTLType *)type dataType]) {
	case MTLDataTypeStruct: return 0x1d;
	case MTLDataTypePointer: return 0x1c;
	case MTLDataTypeTexture: return 2;
	case MTLDataTypeSampler: return 3;
	default: return 0x12;
	}
}

struct Answer { id returns; NSArray *arguments; };

static Answer describe(NSData *library, NSString *function) {
	Answer a = { nil, @[] };
	Facts f;
	if (!library.length || !function.length) return a;
	if (!f.read(Facts::block((const uint8_t *)library.bytes, library.length, function.UTF8String))) return a;
	NSMutableArray *all = [NSMutableArray array];
	for (uint32_t index : f.arguments) {
		uint16_t kind = 0;
		Table t;
		bool with = false;
		std::string name;
		if (!f.node(index, &kind, &t, &with) || kind != kArgument || !with) return a;
		t.text(1, &name);
		id what = type(f, t.number(0));
		id one = what ? [[objc_getClass("MTLBindingInternal") alloc] initWithName:string(name) type:sort(what) access:0 index:all.count active:1 arrayLength:1
			typeDescription:what] : nil;
		if (!one) return a;             // half an answer would be a wrong one
		[all addObject:one];
	}
	a.returns = type(f, f.returns);
	a.arguments = all;
	return a;
}

}  // namespace blade_facts
#endif

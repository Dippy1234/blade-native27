// Reads what test functions take and return from libraries Apple's compiler made here, and then from damaged ones.
#import <Foundation/Foundation.h>
#include "../metal/function_facts.h"
#include <stdio.h>
#include <stdlib.h>
using namespace blade_facts;
static std::string say(id t) {
	if (!t) return "-";
	std::string s = std::to_string((unsigned long)[(MTLType *)t dataType]);
	if ([(MTLType *)t dataType] == MTLDataTypeStruct) {
		s += std::string(":") + [[(id)t valueForKey:@"typeName"] UTF8String] + "{";
		for (MTLStructMember *m in [(MTLStructType *)t members]) s += std::string(m.name.UTF8String) + "=" + std::to_string((unsigned long)m.dataType) + "@" + std::to_string((unsigned long)m.offset) + ";";
		s += "}";
	}
	return s;
}
int main(int c, char **v) {
	NSData *good = [NSData dataWithContentsOfFile:@(v[1])];
	for (int i = 2; i < c; i++) @autoreleasepool {
		Answer a = describe(good, @(v[i]));
		printf("%s %s", v[i], say(a.returns).c_str());
		for (id x in a.arguments) printf(" %s:%s/%d", [[x name] UTF8String], say([x performSelector:@selector(dataTypeDescription)]).c_str(), (int)[(MTLArgument *)x type]);
		puts("");
	}
	// ownership: made and thrown away many times
	for (int i = 0; i < 3000; i++) @autoreleasepool { describe(good, @(v[2 + i % (c - 2)])); }
	srandom(7);
	std::vector<uint8_t> bad;
	for (int i = 0; i < 40000; i++) @autoreleasepool {
		bad.assign((const uint8_t *)good.bytes, (const uint8_t *)good.bytes + good.length);
		for (int k = random() % 6; k >= 0; k--) {
			// mostly in the lists and the description, less in the program between them
			const size_t at = random() % 3 ? (random() % 2 ? random() % 1200 : bad.size() - 1 - random() % (bad.size() / 3)) : random() % bad.size();
			bad[at % bad.size()] = random() % 3 ? (uint8_t)random() : (random() % 2 ? 0xff : 0);
		}
		if (random() % 4 == 0) bad.resize(random() % bad.size());
		std::vector<uint8_t> exact(bad);        // its own block, so that reading past the end is seen
		exact.shrink_to_fit();
		Facts f;
		if (f.read(Facts::block(exact.data(), exact.size(), v[2 + i % (c - 2)]))) {
			for (uint32_t n = 0; n < f.count && n < 64; n++) type(f, n);
		}
	}
	puts("OK");
}

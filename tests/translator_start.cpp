// The first steps of a program start with the pack of a built kernel: translator_start PACK.z SYSTEM-FOLDER PATH...
// Repeats the size checks of fatfile_validate_fatarches, exec_fat_imgact and load_machfile (xnu bsd/kern) on the slice's file.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <zlib.h>
#include "../rootprobe/translator_files.h"
static std::vector<uint8_t> load(const std::string &p, size_t most = SIZE_MAX) {
	std::vector<uint8_t> b; FILE *f = fopen(p.c_str(), "rb"); if (!f) return b;
	uint8_t c[65536]; size_t n; while (b.size() < most && (n = fread(c, 1, sizeof c, f)) > 0) b.insert(b.end(), c, c + n); fclose(f); return b;
}
static bool fits(const uint8_t *page, uint64_t size) {
	const uint32_t at = blade_tf_be(page + 16), len = blade_tf_be(page + 20);
	return blade_tf_be(page) == 0xcafebabe && blade_tf_be(page + 4) == 1 && at >= 28 && UINT32_MAX - len >= at && uint64_t(at) + len <= size;
}
int main(int argc, char **argv) {
	auto z = load(argv[1]); std::vector<uint8_t> pack(64 << 20); uLongf n = pack.size();
	if (uncompress(pack.data(), &n, z.data(), z.size()) != Z_OK || !blade_tf_valid(pack.data(), n)) return puts("BAD PACK"), 1;
	int bad = 0;
	for (int i = 3; i < argc; i++) {
		std::string file = std::string(argv[2]) + "/" + argv[i]; struct stat st;
		auto page = load(file, 4096); const blade_tf_entry *e = blade_tf_find(pack.data(), 1, argv[i], strlen(argv[i]));
		if (stat(file.c_str(), &st) || page.size() < 4096) { printf("%s: cannot be read\n", argv[i]); bad++; continue; }
		if (!e || !blade_tf_arm_only(page.data(), page.size())) { printf("%s: NOT taken over\n", argv[i]); bad++; continue; }
		const uint8_t *from; blade_tf_run(pack.data(), e, 0, &from);
		const bool before = fits(from, st.st_size), now = fits(from, blade_tf_size(e));
		const uint64_t left = blade_tf_run(pack.data(), e, blade_tf_be(from + 16), &from);
		const bool intel = left > 32 && blade_tf_be(from) == 0xcffaedfe && blade_tf_be(from + 4) == 0x07000001;
		printf("%s: size check with Apple's size %s, with the slice's %s, Intel program there: %s\n", argv[i], before ? "ok" : "REFUSED", now ? "ok" : "REFUSED", intel ? "yes" : "NO");
		bad += !now || !intel;
	}
	for (const char *p : {"usr/lib/dyld", "usr/lib/dss_shim.dylib", "usr/lib/windowserver_filter.dylib", "usr/lib/hao", "usr/lib/hao/libhao.dylib", "usr/libexec/hao"})
		if (!blade_tf_find(pack.data(), 0, p, strlen(p))) { printf("%s: MISSING\n", p); bad++; }
	return printf("%s\n", bad ? "FAILED" : "all fine"), bad != 0;
}

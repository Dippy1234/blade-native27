#include "../rootprobe/translator_files.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
typedef std::vector<uint8_t> Bytes;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static uint64_t touch(const Bytes &b) {                 // everything the kernel would read: ASan stops at the first byte outside
	const blade_tf_head *h = (const blade_tf_head *)b.data(); const blade_tf_entry *e = blade_tf_entries(b.data()); uint64_t s = 0;
	for (uint32_t i = 0; i < h->entries; i++) if (e[i].size) s += b[h->data + e[i].at] + b[h->data + e[i].at + e[i].size - 1] + (e[i].kind == BLADE_TF_STUB ? b[h->data + e[i].at + 4096 + e[i].sign_at + e[i].sign_size - 1] : 0);
	return s; }
int main(int, char **v) {
	FILE *f = fopen(v[1], "rb"); CHECK(f); fseek(f, 0, SEEK_END); Bytes b(ftell(f)); rewind(f); CHECK(fread(b.data(), 1, b.size(), f) == b.size());
	CHECK(blade_tf_valid(b.data(), b.size())); CHECK(!blade_tf_valid(b.data(), b.size() - 1));
	const blade_tf_head *h = (const blade_tf_head *)b.data(); const blade_tf_entry *e = blade_tf_entries(b.data()); int stubs = 0;
	for (uint32_t i = 0; i < h->entries; i++) {
		const char *p = (const char *)b.data() + h->paths + e[i].path; const int stub = e[i].kind == BLADE_TF_STUB; stubs += stub;
		CHECK(blade_tf_find(b.data(), stub, p, e[i].path_len) == &e[i]); CHECK(!blade_tf_find(b.data(), !stub, p, e[i].path_len));
		if (!stub) continue;
		const uint8_t *d = &b[h->data + e[i].at];
		CHECK(!blade_tf_arm_only(d, e[i].size)); CHECK(blade_tf_be(d + 16) == BLADE_TF_SLICE && blade_tf_be(d + 16) % 16384 == 0 && blade_tf_be(d + 20) == e[i].size - 4096);
		CHECK(blade_tf_be(d + 4096 + e[i].sign_at) == 0xfade0cc0);          // a signature starts here
		const uint8_t *q; uint64_t n;                                       // as macOS reads it: header, nothing, slice, end
		CHECK(blade_tf_run(b.data(), &e[i], 0, &q) == 4096 && q == d); CHECK(blade_tf_run(b.data(), &e[i], 4095, &q) == 1 && q == d + 4095);
		CHECK(blade_tf_run(b.data(), &e[i], 4096, &q) == BLADE_TF_SLICE - 4096u && !q); CHECK(blade_tf_run(b.data(), &e[i], BLADE_TF_SLICE - 1u, &q) == 1 && !q);
		n = blade_tf_run(b.data(), &e[i], BLADE_TF_SLICE, &q); CHECK(n == e[i].size - 4096 && q == d + 4096 && blade_tf_be(q) == 0xcffaedfe);
		CHECK(blade_tf_run(b.data(), &e[i], BLADE_TF_SLICE + n - 1, &q) == 1 && q == d + e[i].size - 1); CHECK(!blade_tf_run(b.data(), &e[i], BLADE_TF_SLICE + n, &q) && !q);
	}
	const char *want[] = {"usr/lib/dyld", "usr/lib/hao", "usr/lib/hao/libhao.dylib", "usr/lib/hao/if", "usr/libexec/hao"};
	for (const char *w : want) CHECK(blade_tf_find(b.data(), 0, w, strlen(w)));
	CHECK(blade_tf_find(b.data(), 1, "sbin/launchd", 12)); CHECK(!blade_tf_find(b.data(), 0, "usr/lib/libz.dylib", 18));
	auto count = [&](const char *in) { const blade_tf_entry *d = blade_tf_find(b.data(), 0, in, strlen(in)); const char *name; uint32_t n, all = 0;   // a folder's list
		for (uint32_t i = 0; d && (i = blade_tf_next(b.data(), d, i, &name, &n)) < h->entries; i++) { std::string path = std::string(in) + "/" + std::string(name, n);
			if (blade_tf_find(b.data(), 0, path.data(), path.size()) != &e[i]) return 0u; all++; }
		return all; };
	for (const char *in : {"usr/lib/hao", "usr/lib/hao/if", "usr/lib/hao/aot"}) { uint32_t all = 0; const std::string start = std::string(in) + "/";
		for (uint32_t i = 0; i < h->entries; i++) { std::string p((const char *)b.data() + h->paths + e[i].path, e[i].path_len); all += e[i].kind != BLADE_TF_STUB && !p.compare(0, start.size(), start) && p.find('/', start.size()) == std::string::npos; }
		CHECK(count(in) == all); if (strcmp(in, "usr/lib/hao/aot")) CHECK(all); printf("%s: %u\n", in, all); }
	srand(7); int refused = 0; uint64_t sum = 0; Bytes bad = b;
	for (int i = 0; i < 400; i++) { size_t at = i % 4 ? rand() % h->paths : rand() % sizeof *h; uint8_t was = bad[at]; bad[at] ^= 1 << rand() % 8;
		if (blade_tf_valid(bad.data(), bad.size())) sum += touch(bad); else refused++; bad[at] = was; }
	Bytes page(4096); auto put = [&](int at, uint32_t x) { page[at] = x >> 24; page[at + 1] = x >> 16; page[at + 2] = x >> 8; page[at + 3] = x; };
	CHECK(!blade_tf_arm_only(page.data(), 4096)); put(0, 0xcffaedfe); put(4, 0x0c000001); CHECK(!blade_tf_arm_only(page.data(), 4096));
	put(12, 0x02000000); CHECK(blade_tf_arm_only(page.data(), 4096)); CHECK(!blade_tf_arm_only(page.data(), 4095));
	put(0, 0xcafebabe); put(4, 2); put(8, 0x0100000c); put(28, 0x0100000c); CHECK(blade_tf_arm_only(page.data(), 4096)); put(28, 0x01000007); CHECK(!blade_tf_arm_only(page.data(), 4096));
	put(4, 0xffffffff); CHECK(!blade_tf_arm_only(page.data(), 4096));
	printf("ok: %u entries, %d programs; damaged packs: %d of 400 refused, the others stayed inside (%d)\n", h->entries, stubs, refused, (int)(sum & 1));
}

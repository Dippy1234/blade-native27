// The kernel's view code against files. "pack LIST": LIST has "path<TAB>Apple's file<TAB>expected file" lines.
#include "../rootprobe/translator_view.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
typedef std::vector<uint8_t> Bytes;
static Bytes load(const std::string &p) { Bytes b; if (FILE *f = fopen(p.c_str(), "rb")) { fseek(f, 0, SEEK_END); b.resize(ftell(f)); rewind(f); if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear(); fclose(f); } return b; }
static int own(void *c, uint64_t o, uint8_t *to, uint64_t n) { Bytes &b = *(Bytes *)c; if (o > b.size() || n > b.size() - o) return 5; memcpy(to, &b[o], n); return 0; }
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(int, char **v) {
	Bytes pack = load(v[1]); CHECK(blade_tv_valid(pack.data(), pack.size()));
	FILE *f = fopen(v[2], "r"); CHECK(f); char line[8192]; int n = 0; uint64_t bytes = 0;
	while (fgets(line, sizeof line, f)) {
		std::string s(line); s.pop_back(); size_t a = s.find('\t'), b = s.find('\t', a + 1);
		std::string path = s.substr(0, a); Bytes mine = load(s.substr(a + 1, b - a - 1)), want = load(s.substr(b + 1));
		const blade_tv_entry *e = blade_tv_find(pack.data(), path.data(), path.size(), mine.size());
		CHECK(e && e->view_size == want.size());
		CHECK(!blade_tv_find(pack.data(), path.data(), path.size(), mine.size() + 1));
		CHECK(!blade_tv_find(pack.data(), path.data(), path.size() - 1, mine.size()));
		Bytes got(want.size() + 4096); uint64_t done;
		for (uint64_t at = 0; at < want.size(); at += 4096) {                   // as the kernel pages it in
			CHECK(!blade_tv_read(pack.data(), e, at, &got[at], 4096, own, &mine, &done) && done == (want.size() - at < 4096 ? want.size() - at : 4096)); }
		CHECK(!memcmp(got.data(), want.data(), want.size()));
		srand(n); for (int i = 0; i < 200; i++) {                               // odd places and lengths
			uint64_t at = ((uint64_t)rand() * 7919) % want.size(), len = 1 + rand() % 70000; Bytes part(len);
			CHECK(!blade_tv_read(pack.data(), e, at, part.data(), len, own, &mine, &done) && !memcmp(part.data(), &want[at], done)); }
		CHECK(!blade_tv_read(pack.data(), e, want.size(), got.data(), 10, own, &mine, &done) && done == 0);
		n++; bytes += want.size();
	}
	int refused = 0; srand(1);                                                 // a damaged pack is refused or stays inside itself
	const blade_tv_head *h = (const blade_tv_head *)pack.data();
	for (int i = 0; i < 300; i++) { Bytes bad = pack; bad[rand() % (h->paths ? h->paths : 1)] ^= 1 << rand() % 8; refused += !blade_tv_valid(bad.data(), bad.size()); }
	CHECK(!blade_tv_valid(pack.data(), pack.size() - 1));
	printf("%d programs put together exactly, %llu MB; %d of 300 damaged packs refused\n", n, bytes >> 20, refused);
	return n ? 0 : 1;
}

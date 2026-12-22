// The kernel's own folder listing (blade_tr_op_readdir, cut out of rootprobe/translator.c by tests/test_translator_list.py) outside the kernel,
// read as macOS reads it: buffers of several sizes, one call after the other, each entry checked as vnode_readdir64 does.
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "../rootprobe/translator_files.h"
#define NODES 65600
typedef long long off_t_; typedef unsigned ino_k;
struct dirent_k { ino_k d_ino; uint16_t d_reclen; uint8_t d_type, d_namlen; char d_name[256]; };        // xnu bsd/sys/dirent.h, in the kernel
struct uio { long long offset; std::vector<uint8_t> out; size_t room; };
struct blade_tr_node { const blade_tf_entry *e; const uint8_t *pack; };
struct vnode { bool dir; blade_tr_node *n; }; typedef vnode *vnode_t;
struct vnop_readdir_args { vnode_t a_vp; uio *a_uio; int a_flags; int *a_eofflag, *a_numdirent; };
static blade_tr_node blade_tr_nodes[NODES];
static blade_tr_node *blade_tr_node_of(vnode_t v) { return v->n; }
static bool vnode_isdir(vnode_t v) { return v->dir; }
static long long uio_offset(uio *u) { return u->offset; }
static void uio_setoffset(uio *u, long long o) { u->offset = o; }
static long long uio_resid(uio *u) { return (long long)(u->room - u->out.size()); }
static int uiomove(char *p, int n, uio *u) { if (uio_resid(u) < n) return EFAULT; u->out.insert(u->out.end(), p, p + n); u->offset += n; return 0; }
#define bzero(p, n) memset(p, 0, n)
enum { VNODE_READDIR_EXTENDED = 1, VNODE_READDIR_REQSEEKOFF = 2, DT_DIR = 4, DT_REG = 8 };
#define NAME_MAX 255
typedef char *caddr_t;
#define dirent dirent_k
#define ino_t ino_k
#include LISTING
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static int list(blade_tr_node *n, size_t room, std::set<std::string> &names, int &calls) {
	vnode v = {true, n}; long long at = 0; int eof = 0;
	for (calls = 0; !eof && calls < 100000; calls++) {
		uio u = {at, {}, room}; int num = -1; vnop_readdir_args a = {&v, &u, 0, &eof, &num};
		int error = blade_tr_op_readdir(&a); if (error) return error;
		size_t p = 0; int seen = 0;
		while (p < u.out.size()) {
			const dirent_k *d = (const dirent_k *)&u.out[p];
			if (p + offsetof(dirent_k, d_name) > u.out.size() || p + d->d_reclen > u.out.size() || ((offsetof(dirent_k, d_name) + d->d_namlen + 1 + 3) & ~3ul) > d->d_reclen || d->d_reclen % 4) return -1;
			if (d->d_name[d->d_namlen] || strlen(d->d_name) != d->d_namlen || !d->d_ino) return -2;
			if (!names.insert(d->d_name).second) return -3;                 // twice
			const std::string name = d->d_name;
			if (name != "." && name != "..") { const blade_tf_entry *e = blade_tf_entries(n->pack) + d->d_ino - 16;
				const std::string path((const char *)n->pack + ((const blade_tf_head *)n->pack)->paths + e->path, e->path_len);
				if (path.substr(path.rfind('/') + 1) != name || d->d_type != (e->kind == BLADE_TF_FOLDER ? DT_DIR : DT_REG)) return -4; }
			p += d->d_reclen; seen++;
		}
		if (seen != num || (!seen && !eof)) return -5;
		at = u.offset;
	}
	return 0;
}
int main(int argc, char **v) {
	FILE *f = fopen(v[1], "rb"); CHECK(f); fseek(f, 0, SEEK_END); std::vector<uint8_t> b(ftell(f)); rewind(f); CHECK(fread(b.data(), 1, b.size(), f) == b.size());
	CHECK(blade_tf_valid(b.data(), b.size())); const blade_tf_head *h = (const blade_tf_head *)b.data(); const blade_tf_entry *e = blade_tf_entries(b.data());
	for (uint32_t i = 0; i < h->entries; i++) blade_tr_nodes[i] = {&e[i], b.data()};
	for (int k = 2; k + 1 < argc; k += 2) {
		const blade_tf_entry *d = blade_tf_find(b.data(), 0, v[k], strlen(v[k])); CHECK(d);
		std::set<std::string> first; int calls;
		for (size_t room : {8192 * 3 / 8, 32768 * 3 / 8, 87371 * 3 / 8, 300, 1 << 20}) {
			std::set<std::string> names; int error = list(&blade_tr_nodes[d - e], room, names, calls); if (error) printf("%s with %zu bytes: %d\n", v[k], room, error);
			CHECK(!error); CHECK(names.count(".") && names.count("..") && names.size() == (size_t)atoi(v[k + 1]) + 2); if (first.empty()) first = names; CHECK(names == first); }
		std::set<std::string> none; CHECK(list(&blade_tr_nodes[d - e], 8, none, calls) == EINVAL);
		vnode dir = {true, &blade_tr_nodes[d - e]}, file = {false, dir.n}, empty = {true, nullptr}; int eof = 0, num = 0;
		uio far = {1ll << 40, {}, 4096}, back = {-1, {}, 4096}, u = {0, {}, 4096}; vnop_readdir_args a = {&dir, &far, 0, &eof, &num};
		CHECK(!blade_tr_op_readdir(&a) && eof && !num); a.a_uio = &back; CHECK(blade_tr_op_readdir(&a) == EINVAL);
		a = {&dir, &u, VNODE_READDIR_EXTENDED, &eof, &num}; CHECK(blade_tr_op_readdir(&a) == EINVAL); a.a_flags = 0; a.a_vp = &file; CHECK(blade_tr_op_readdir(&a) == ENOTDIR);
		a = {&empty, &u, 0, nullptr, nullptr}; CHECK(!blade_tr_op_readdir(&a) && u.out.size() == 24);
	}
	puts("ok"); return 0;
}

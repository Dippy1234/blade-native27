/*
 * The page checksums of the Intel library cache, made once by tools/cs4k.py. Included by ubc_subr.c (patches/0004, tools/root_mount.py).
 * Without them every start read and checked all 6.9 GB: 12 seconds.
 *
 * What makes the file trustworthy: blade-cs4k= in the start-up arguments is the SHA-256 of its first 4 KiB, those hold the SHA-256 of each
 * part, and a part belongs to one cdhash, which the kernel worked out itself. Whatever does not fit: the caller reads the whole file as before.
 */
#define BLADE_CS4K_FILE "/System/Volumes/Preboot/blade-cs4k"
#define BLADE_CS4K_HEAD 4096

struct blade_cs4k_part {
	uint8_t cdhash[20];
	uint32_t hash_size;
	uint64_t limit, at, size;
	uint8_t sum[32];
	uint8_t spare[16];
};
struct blade_cs4k_head {
	char magic[8];
	uint32_t parts, zero;
	struct blade_cs4k_part part[];
};
_Static_assert(sizeof(struct blade_cs4k_part) == 96 && sizeof(struct blade_cs4k_head) == 16, "tools/cs4k.py writes it so");

/* 64 small hexadecimal digits */
static bool
blade_cs4k_wanted(const char *text, uint8_t sum[32])
{
	for (int i = 0; i < 64; i++) {
		const char c = text[i];
		const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
		if (v < 0) {
			return false;
		}
		sum[i / 2] = (uint8_t)(i % 2 ? sum[i / 2] | v : v << 4);
	}
	return text[64] == 0;
}

static bool
blade_cs4k_sum_is(const void *data, size_t size, const uint8_t sum[32])
{
	uint8_t found[32];
	SHA256_CTX ctx;

	SHA256_Init(&ctx);
	SHA256_Update(&ctx, data, size);
	SHA256_Final(found, &ctx);
	return bcmp(found, sum, sizeof(found)) == 0;
}

static bool
blade_cs4k_read(vnode_t vp, void *to, uint64_t size, uint64_t at)
{
	int left = 0;

	return vn_rdwr(UIO_READ, vp, (caddr_t)to, (int)size, (off_t)at, UIO_SYSSPACE, IO_UNIT | IO_NODELOCKED,
	           vfs_context_ucred(vfs_context_kernel()), &left, vfs_context_proc(vfs_context_kernel())) == 0 && left == 0;
}

/* Fills `hashes` (size bytes: one checksum for each 4 KiB page of the signed part). False: nothing in it may be used. */
static bool
blade_cs4k_load(const uint8_t cdhash[20], uint64_t limit, uint32_t hash_size, uint8_t *hashes, uint64_t size)
{
	char text[72] = "";
	uint8_t sum[32];
	struct blade_cs4k_head *head = NULL;
	vnode_t vp = NULLVP;
	const char *why = "no file";
	bool good = false;

	if (!PE_parse_boot_argn("blade-cs4k", text, sizeof(text))) {
		return false;
	}
	text[sizeof(text) - 1] = 0;
	if (!blade_cs4k_wanted(text, sum) || size == 0 || size > (64U << 20)) {
		return false;
	}
	if (vnode_lookup(BLADE_CS4K_FILE, VNODE_LOOKUP_NOFOLLOW, &vp, vfs_context_kernel()) != 0) {
		goto out;
	}
	why = "not a file";
	if (!vnode_isreg(vp)) {
		goto out;
	}
	why = "the first page is not right";
	head = kalloc_data(BLADE_CS4K_HEAD, Z_WAITOK);
	if (head == NULL || !blade_cs4k_read(vp, head, BLADE_CS4K_HEAD, 0) || !blade_cs4k_sum_is(head, BLADE_CS4K_HEAD, sum) ||
	    bcmp(head->magic, "BLCS4K01", 8) != 0 || head->parts > (BLADE_CS4K_HEAD - sizeof(*head)) / sizeof(head->part[0])) {
		goto out;
	}
	why = "not in it";
	for (uint32_t i = 0; i < head->parts; i++) {
		const struct blade_cs4k_part *p = &head->part[i];
		if (bcmp(p->cdhash, cdhash, sizeof(p->cdhash)) != 0) {
			continue;
		}
		why = "its part is not right";
		good = p->limit == limit && p->hash_size == hash_size && p->size == size && p->at < (1ULL << 40) &&
		    blade_cs4k_read(vp, hashes, size, p->at) && blade_cs4k_sum_is(hashes, size, p->sum);
		break;
	}
out:
	if (vp != NULLVP) {
		vnode_put(vp);
	}
	if (head != NULL) {
		kfree_data(head, BLADE_CS4K_HEAD);
	}
	printf("blade-cs4k: %02x%02x%02x%02x, %llu MB: %s\n", cdhash[0], cdhash[1], cdhash[2], cdhash[3], limit >> 20,
	    good ? "checksums taken from the file" : why);
	return good;
}

/* Intel's display firmware for the dark screen (screen_dark.inc). The installer puts it there; it is not part of this kernel. */
#define BLADE_DISPLAY_FILE "/System/Volumes/Preboot/blade-display-firmware"
extern bool blade_display_file(uint8_t *to, size_t size);
bool
blade_display_file(uint8_t *to, size_t size)
{
	static const char wanted[] = "3c013ef0ad96ba73aee8e5bd04a8e27cc9b1c6e9183b1a83ce124485f325afca";
	uint8_t sum[32];
	vnode_t vp = NULLVP;

	if (!blade_cs4k_wanted(wanted, sum) || vnode_lookup(BLADE_DISPLAY_FILE, VNODE_LOOKUP_NOFOLLOW, &vp, vfs_context_kernel()) != 0) {
		return false;
	}
	const bool good = vnode_isreg(vp) && blade_cs4k_read(vp, to, size, 0) && blade_cs4k_sum_is(to, size, sum);
	vnode_put(vp);
	return good;
}

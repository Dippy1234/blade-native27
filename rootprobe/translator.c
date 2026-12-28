/*
 * The translator (hao) from the EFI. Apple's files on the disk are never changed and never shown differently.
 *  - blade_translator_lookup: a few names Apple's system does not have (/usr/lib/hao, /usr/libexec/hao, two display libraries) and dyld
 *    are answered from memory. Nothing else is looked at.
 *  - blade_translator_begin/_end: an ARM-only program on the list is started with its Intel slice from memory, but the process still
 *    belongs to Apple's file: its path, its owner and set-uid marks, its place in the sandbox. hao then reads the ARM code from Apple's file.
 *  - Any other ARM-only program (a new app, a program of a later macOS) gets its Intel slice made here, when it starts, from the program
 *    itself (translator_make.h). That slice lives as long as a process uses it.
 * Boot argument blade-translator=1 switches it on. Without it, or if anything here fails, macOS goes its own way.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/proc_internal.h>
#include <sys/kauth.h>
#include <sys/vnode_internal.h>
#include <sys/mount_internal.h>
#include <sys/namei.h>
#include <sys/ubc_internal.h>
#include <sys/uio_internal.h>
#include <sys/imgact.h>
#include <sys/spawn_internal.h>
#include <miscfs/specfs/specdev.h>
#include <vfs/vfs_support.h>
#include <kern/locks.h>
#include <kern/kalloc.h>
#include <vm/vm_kern_xnu.h>
#include <pexpert/pexpert.h>
#include <libkern/zlib.h>
#include <libkern/crypto/sha2.h>
#include "translator_files.h"
#include "translator_make.h"
#include "darwin27/say.h"

extern const uint8_t blade_translator_pack[];
extern const uint32_t blade_translator_packed, blade_translator_size;
extern int kernel_mount(const char *, vnode_t, vnode_t, const char *, void *, size_t, int, uint32_t, vfs_context_t);
void blade_translator_start(void);
bool blade_translator_lookup(vnode_t dvp, vnode_t *vpp, struct componentname *cnp, int *error);
const char *blade_translator_name(const char *name);
void blade_translator_begin(struct image_params *imgp);
int blade_translator_end(struct image_params *imgp);
bool blade_translator_own(vnode_t text, off_t *offset, uint8_t *hash, uint8_t *kind);

#define BLADE_TR_ON "/System/Volumes/FieldServiceRepair"        /* an empty folder on every macOS 27: only the mount's place */
struct blade_tr_node {
	const struct blade_tf_entry *e;
	const uint8_t *pack;                                    /* what e belongs to */
	vnode_t vp, own;
	uint32_t fsid, own_vid;
	uint64_t fileid;
	uint64_t made;                                          /* the size of its own pack, if the slice was made here; 0: from the EFI */
	LIST_ENTRY(blade_tr_node) next;                         /* those made here */
};

static LCK_GRP_DECLARE(blade_tr_group, "blade-translator");
static LCK_MTX_DECLARE(blade_tr_lock, &blade_tr_group);
static const uint8_t *blade_tr_pack;
static struct blade_tr_node *blade_tr_nodes;                    /* one for each entry of the pack */
static mount_t blade_tr_mount;
static vnode_t blade_tr_root, blade_tr_lib, blade_tr_libexec;   /* the last two: Apple's /usr/lib and /usr/libexec */
/* AirDrop's direct link: 27's plug-in for mDNSResponder is ARM only, mDNSResponder runs its Intel half. With Apple's Intel plug-in of 26.7.3
 * in the pack (BLADE_D2D when building), it is given in this folder. */
/* The keyboard filter (holding a key, Caps Lock, its light) is ARM only too, in a form hao cannot give to IOKit: ours, built for Intel from
 * Apple's source (tools/keyboard_filter.sh, BLADE_KEYS when building). */
static const char blade_tr_keys_in[] = "System/Library/HIDPlugins/IOHIDKeyboardFilter.plugin/Contents/MacOS/";
static const char blade_tr_scroll_in[] = "System/Library/HIDPlugins/IOHIDPointerScrollFilter.plugin/Contents/MacOS/";   /* keyboard/scroll_filter.cpp, BLADE_SCROLL */
static const char blade_tr_d2d_in[] = "System/Library/PrivateFrameworks/DeviceToDeviceManager.framework/PlugIns/awdl_d2d.bundle/Contents/MacOS/";
static struct {
	const char *in, *file, *what;
	vnode_t vp;
} blade_tr_plugins[] = {
	{ blade_tr_d2d_in, "awdl_d2d", "AirDrop's plug-in", NULLVP },
	{ blade_tr_keys_in, "IOHIDKeyboardFilter", "the keyboard filter", NULLVP },
	{ blade_tr_scroll_in, "IOHIDPointerScrollFilter", "the scroll filter", NULLVP },
};
#define BLADE_TR_PLUGINS (sizeof(blade_tr_plugins) / sizeof(blade_tr_plugins[0]))
static bool blade_tr_on;
static char blade_tr_cryptexes[24];                             /* another name for Preboot's Cryptexes; empty: none */
static int (**blade_tr_ops)(void *);
static uint32_t blade_tr_started, blade_tr_made, blade_tr_refused;
static LIST_HEAD(, blade_tr_node) blade_tr_list = LIST_HEAD_INITIALIZER(blade_tr_list);     /* blade_tr_lock */
/* to the log, and to the screen for a start that never gets as far as the log's volume */
#define blade_tr_tell(...) do { blade_say(__VA_ARGS__); printf(__VA_ARGS__); } while (0)

static const char *
blade_tr_path(const uint8_t *pack, const struct blade_tf_entry *e)
{
	return (const char *)pack + ((const struct blade_tf_head *)pack)->paths + e->path;
}
static const uint8_t *
blade_tr_data(const uint8_t *pack, const struct blade_tf_entry *e)
{
	return pack + ((const struct blade_tf_head *)pack)->data + e->at;
}

/* The entry's vnode with an iocount. The first time it is made, and then kept for good. parent: the folder it is in, on any volume. */
static int
blade_tr_vnode(const struct blade_tf_entry *e, vnode_t parent, vnode_t own, vnode_t *vpp)
{
	struct blade_tr_node *n = &blade_tr_nodes[e - blade_tf_entries(blade_tr_pack)];
	struct vnode_fsparam p = {0};
	struct componentname cn = {0};
	const char *path = blade_tr_path(blade_tr_pack, e);
	uint32_t at = e->path_len;
	int error = 0;

	lck_mtx_lock(&blade_tr_lock);
	if (n->vp != NULLVP) {
		error = own != NULLVP && n->own != own ? ESTALE : vnode_getwithref(n->vp);
		if (!error && own != NULLVP) {          /* the system volume's number changes during the start: mount ran before that */
			struct vnode_attr now;
			VATTR_INIT(&now);
			VATTR_WANTED(&now, va_fsid);
			VATTR_WANTED(&now, va_fileid);
			if (vnode_getattr(own, &now, vfs_context_kernel()) == 0) {
				n->fsid = now.va_fsid;
				n->fileid = now.va_fileid;
			}
		}
		if (!error) {
			*vpp = n->vp;
		}
		goto out;
	}
	if (own != NULLVP) {
		struct vnode_attr va;
		VATTR_INIT(&va);
		VATTR_WANTED(&va, va_fsid);
		VATTR_WANTED(&va, va_fileid);
		if ((error = vnode_getattr(own, &va, vfs_context_kernel())) != 0) {
			goto out;
		}
		n->fsid = va.va_fsid;
		n->fileid = va.va_fileid;
	}
	while (at && path[at - 1] != '/') {
		at--;
	}
	cn.cn_nameptr = __DECONST(char *, path + at);
	cn.cn_namelen = (int)(e->path_len - at);
	n->e = e;
	n->pack = blade_tr_pack;
	p.vnfs_mp = blade_tr_mount;
	p.vnfs_vtype = e->kind == BLADE_TF_FOLDER ? VDIR : VREG;
	p.vnfs_str = "blade-translator";
	p.vnfs_dvp = parent;
	p.vnfs_fsnode = n;
	p.vnfs_vops = blade_tr_ops;
	p.vnfs_filesize = (off_t)blade_tf_size(e);
	p.vnfs_cnp = &cn;
	p.vnfs_flags = VNFS_NOCACHE | VNFS_CANTCACHE;
	*vpp = NULLVP;
	if ((error = vnode_create(VNCREATE_FLAVOR, VCREATESIZE, &p, vpp)) != 0) {
		goto out;
	}
	vnode_settag(*vpp, VT_OTHER);
	if (vnode_ref(*vpp) != 0 || (own != NULLVP && vnode_ref(own) != 0)) {
		panic("blade-translator: no reference on a new file");
	}
	n->own = own;
	n->vp = *vpp;
out:
	lck_mtx_unlock(&blade_tr_lock);
	return error;
}

static struct blade_tr_node *
blade_tr_node_of(vnode_t vp)
{
	return (struct blade_tr_node *)vnode_fsnode(vp);
}

/*
 * Translations made before a program starts (tools/translate_ahead.sh). hao looks for them in its own folder /usr/lib/hao/aot first; they
 * are kept in /Library/Apple, on the data volume, because programs in a sandbox may read there and not in /private/var/db/hao. hao checks
 * each one: its owner, its rights, and the program it was made from.
 */
static vnode_t
blade_tr_ready(const char *name, size_t n)
{
	static const char in[] = "/Library/Apple/usr/lib/hao/aot/";
	vnode_t vp = NULLVP;
	char path[sizeof(in) + 48];

	if (n < 5 || n > 47 || name[0] == '.' || memchr(name, '/', n) != NULL || memcmp(name + n - 4, ".aot", 4) != 0) {
		return NULLVP;
	}
	memcpy(path, in, sizeof(in) - 1);
	memcpy(path + sizeof(in) - 1, name, n);
	path[sizeof(in) - 1 + n] = 0;
	return vnode_lookup(path, VNODE_LOOKUP_NOFOLLOW, &vp, vfs_context_kernel()) == 0 ? vp : NULLVP;
}

static int
blade_tr_op_lookup(struct vnop_lookup_args *ap)
{
	struct blade_tr_node *n = blade_tr_node_of(ap->a_dvp);
	struct componentname *cnp = ap->a_cnp;
	const struct blade_tf_entry *e = NULL;
	char *path;
	size_t have, want;

	if (n == NULL || n->e == NULL || n->e->kind != BLADE_TF_FOLDER) {       /* the mount's own empty root */
		return cnp->cn_nameiop == LOOKUP ? ENOENT : EROFS;
	}
	if (cnp->cn_flags & ISDOTDOT) {
		*ap->a_vpp = vnode_getparent(ap->a_dvp);
		return *ap->a_vpp != NULLVP ? 0 : ENOENT;
	}
	have = n->e->path_len;
	want = have + 1 + (size_t)cnp->cn_namelen;
	path = zalloc(ZV_NAMEI);
	if (want < MAXPATHLEN) {
		memcpy(path, blade_tr_path(n->pack, n->e), have);
		path[have] = '/';
		memcpy(path + have + 1, cnp->cn_nameptr, (size_t)cnp->cn_namelen);
		e = blade_tf_find(blade_tr_pack, 0, path, want);
	}
	zfree(ZV_NAMEI, path);
	if (e == NULL && cnp->cn_nameiop == LOOKUP && have == sizeof("usr/lib/hao/aot") - 1 &&
	    memcmp(blade_tr_path(n->pack, n->e), "usr/lib/hao/aot", have) == 0) {
		*ap->a_vpp = blade_tr_ready(cnp->cn_nameptr, (size_t)cnp->cn_namelen);
		return *ap->a_vpp != NULLVP ? 0 : ENOENT;
	}
	if (e == NULL) {
		return cnp->cn_nameiop == LOOKUP || cnp->cn_nameiop == DELETE || !(cnp->cn_flags & ISLASTCN) ? ENOENT : EROFS;
	}
	return blade_tr_vnode(e, ap->a_dvp, NULLVP, ap->a_vpp);
}

static int
blade_tr_op_getattr(struct vnop_getattr_args *ap)
{
	struct blade_tr_node *n = blade_tr_node_of(ap->a_vp);
	const struct blade_tf_entry *e = n ? n->e : NULL;
	struct vnode_attr *va = ap->a_vap;
	const struct timespec then = {.tv_sec = 1766361600, .tv_nsec = 0};       /* fixed: the same at every start */
	const uint64_t size = e ? blade_tf_size(e) : 0;

	VATTR_RETURN(va, va_nlink, 1);
	VATTR_RETURN(va, va_uid, 0);
	VATTR_RETURN(va, va_gid, 0);
	VATTR_RETURN(va, va_mode, (mode_t)((e && e->kind != BLADE_TF_FOLDER ? S_IFREG : S_IFDIR) | (e ? e->mode : 0555)));
	VATTR_RETURN(va, va_flags, 0);
	VATTR_RETURN(va, va_data_size, size);
	VATTR_RETURN(va, va_total_size, size);
	VATTR_RETURN(va, va_data_alloc, round_page_64(size));
	VATTR_RETURN(va, va_total_alloc, round_page_64(size));
	VATTR_RETURN(va, va_iosize, PAGE_SIZE);
	VATTR_RETURN(va, va_access_time, then);
	VATTR_RETURN(va, va_modify_time, then);
	VATTR_RETURN(va, va_change_time, then);
	VATTR_RETURN(va, va_create_time, then);
	VATTR_RETURN(va, va_filerev, 0);
	VATTR_RETURN(va, va_gen, 0);
	/* hao compares the file its header is mapped from with the program it opens: a slice answers with Apple's file's numbers */
	if (e && e->kind == BLADE_TF_STUB) {
		VATTR_RETURN(va, va_fsid, n->fsid);
		va->va_vaflags |= VA_USEFSID;           /* else the caller puts this mount's number there */
		VATTR_RETURN(va, va_fileid, n->fileid);
	} else {
		VATTR_RETURN(va, va_fileid, e ? (uint64_t)(n - blade_tr_nodes) + 16 : 2);
	}
	return 0;
}

/*
 * What a folder holds. hao lists /usr/lib/hao/if before it uses any definition: with no list it uses none, and says nothing.
 * The place in the list: 0 and 1 are "." and "..", then the entry's number in the pack + 2. The caller turns these into the 64-bit form.
 */
static int
blade_tr_op_readdir(struct vnop_readdir_args *ap)
{
	struct blade_tr_node *n = blade_tr_node_of(ap->a_vp);
	const struct blade_tf_entry *folder = n ? n->e : NULL;
	const off_t start = uio_offset(ap->a_uio);
	const uint32_t entries = folder ? ((const struct blade_tf_head *)n->pack)->entries : 0;
	uint32_t at;
	int error = 0, count = 0, end = 0;

	if (!vnode_isdir(ap->a_vp)) {
		return ENOTDIR;
	}
	if ((ap->a_flags & (VNODE_READDIR_EXTENDED | VNODE_READDIR_REQSEEKOFF)) || start < 0) {
		return EINVAL;
	}
	at = start > (off_t)entries + 2 ? entries + 2 : (uint32_t)start;
	for (;;) {
		struct dirent d;
		const char *name = "..";
		uint32_t len = at + 1;                  /* of "." and ".." */

		bzero(&d, sizeof(d));
		d.d_type = DT_DIR;
		d.d_ino = 2;
		if (at >= 2) {
			at = (folder ? blade_tf_next(n->pack, folder, at - 2, &name, &len) : 0) + 2;
			if (at - 2 >= entries) {
				end = 1;
				break;
			}
			d.d_type = blade_tf_entries(n->pack)[at - 2].kind == BLADE_TF_FOLDER ? DT_DIR : DT_REG;
			d.d_ino = at - 2 + 16;          /* as getattr says */
		} else if (at == 0 && folder) {
			d.d_ino = (ino_t)(n - blade_tr_nodes) + 16;
		}
		if (len > NAME_MAX) {
			at++;
			continue;
		}
		d.d_namlen = (uint8_t)len;
		d.d_reclen = (uint16_t)((offsetof(struct dirent, d_name) + len + 1 + 3) & ~3ul);
		memcpy(d.d_name, name, len);
		if (uio_resid(ap->a_uio) < d.d_reclen) {
			error = count ? 0 : EINVAL;
			break;
		}
		if ((error = uiomove((caddr_t)&d, d.d_reclen, ap->a_uio)) != 0) {
			break;
		}
		count++;
		at++;
	}
	uio_setoffset(ap->a_uio, at);
	if (ap->a_eofflag) {
		*ap->a_eofflag = end;
	}
	if (ap->a_numdirent) {
		*ap->a_numdirent = count;
	}
	return error;
}

static const uint8_t blade_tr_zeros[PAGE_SIZE];

static int
blade_tr_op_read(struct vnop_read_args *ap)
{
	struct blade_tr_node *n = blade_tr_node_of(ap->a_vp);

	if (n == NULL || n->e == NULL || n->e->kind == BLADE_TF_FOLDER) {
		return EISDIR;
	}
	if (uio_offset(ap->a_uio) < 0) {
		return EINVAL;
	}
	while (uio_resid(ap->a_uio) > 0) {
		const uint8_t *from;
		uint64_t some = blade_tf_run(n->pack, n->e, (uint64_t)uio_offset(ap->a_uio), &from);
		if (some == 0) {
			break;
		}
		some = MIN(some, (uint64_t)uio_resid(ap->a_uio));
		if (from == NULL) {
			from = blade_tr_zeros;
			some = MIN(some, sizeof(blade_tr_zeros));
		}
		const int error = uiomove((const char *)from, (int)MIN(some, 1u << 30), ap->a_uio);
		if (error) {
			return error;
		}
	}
	return 0;
}

static int
blade_tr_op_pagein(struct vnop_pagein_args *ap)
{
	struct blade_tr_node *n = blade_tr_node_of(ap->a_vp);
	const bool commit = (ap->a_flags & UPL_NOCOMMIT) == 0;
	vm_offset_t to;
	int error = 0;

	if (ap->a_pl == NULL || n == NULL || n->e == NULL || ap->a_f_offset < 0 || (uint64_t)ap->a_f_offset >= blade_tf_size(n->e)) {
		error = EINVAL;
	} else if (ubc_upl_map(ap->a_pl, &to) != KERN_SUCCESS) {
		error = ENOMEM;
	} else {
		for (size_t done = 0; done < ap->a_size;) {
			const uint8_t *from;
			uint64_t some = blade_tf_run(n->pack, n->e, (uint64_t)ap->a_f_offset + done, &from);
			some = some ? MIN(some, ap->a_size - done) : ap->a_size - done;
			if (from != NULL) {
				memcpy((void *)(to + ap->a_pl_offset + done), from, some);
			} else {
				bzero((void *)(to + ap->a_pl_offset + done), some);
			}
			done += some;
		}
		(void)ubc_upl_unmap(ap->a_pl);
	}
	if (commit && ap->a_pl != NULL) {
		if (error) {
			ubc_upl_abort_range(ap->a_pl, ap->a_pl_offset, (upl_size_t)ap->a_size, UPL_ABORT_ERROR | UPL_ABORT_FREE_ON_EMPTY);
		} else {
			ubc_upl_commit_range(ap->a_pl, ap->a_pl_offset, (upl_size_t)ap->a_size, UPL_COMMIT_FREE_ON_EMPTY);
		}
	}
	return error;
}

static int
blade_tr_op_open(struct vnop_open_args *ap)
{
	return ap->a_mode & FWRITE ? EROFS : 0;
}
static int
blade_tr_op_fine(__unused void *ap)
{
	return 0;
}
static int
blade_tr_op_pathconf(struct vnop_pathconf_args *ap)
{
	switch (ap->a_name) {
	case _PC_LINK_MAX: *ap->a_retval = 1; return 0;
	case _PC_NAME_MAX: *ap->a_retval = NAME_MAX; return 0;
	case _PC_PATH_MAX: *ap->a_retval = PATH_MAX; return 0;
	case _PC_CASE_SENSITIVE: *ap->a_retval = 1; return 0;
	case _PC_CASE_PRESERVING: *ap->a_retval = 1; return 0;
	default: return EINVAL;
	}
}
static int
blade_tr_op_reclaim(struct vnop_reclaim_args *ap)
{
	struct blade_tr_node *n = blade_tr_node_of(ap->a_vp);

	if (n != NULL && n->made) {     /* the last process that used it is gone */
		lck_mtx_lock(&blade_tr_lock);
		LIST_REMOVE(n, next);
		lck_mtx_unlock(&blade_tr_lock);
		vnode_clearfsnode(ap->a_vp);
		uint8_t *pack = __DECONST(uint8_t *, n->pack);
		kfree_data(pack, n->made);
		kmem_free(kernel_map, (vm_offset_t)n, PAGE_SIZE);
		return 0;
	}
	if (n != NULL) {                /* only when the mount is forced off at shut-down */
		lck_mtx_lock(&blade_tr_lock);
		blade_tr_on = false;
		n->vp = NULLVP;
		lck_mtx_unlock(&blade_tr_lock);
	}
	vnode_clearfsnode(ap->a_vp);
	return 0;
}

#define OP(name, function) {.opve_op = &vnop_##name##_desc, .opve_impl = (int (*)(void *))(void (*)(void))function}
static const struct vnodeopv_entry_desc blade_tr_op_list[] = {
	OP(default, vn_default_error), OP(lookup, blade_tr_op_lookup), OP(open, blade_tr_op_open), OP(close, blade_tr_op_fine),
	OP(getattr, blade_tr_op_getattr), OP(readdir, blade_tr_op_readdir), OP(read, blade_tr_op_read), OP(mmap, blade_tr_op_fine), OP(mnomap, blade_tr_op_fine),
	OP(fsync, blade_tr_op_fine), OP(inactive, blade_tr_op_fine), OP(reclaim, blade_tr_op_reclaim), OP(pathconf, blade_tr_op_pathconf),
	OP(pagein, blade_tr_op_pagein), {.opve_op = NULL, .opve_impl = NULL}};
#undef OP
static const struct vnodeopv_desc blade_tr_op_desc = {.opv_desc_vector_p = &blade_tr_ops, .opv_desc_ops = blade_tr_op_list};

static int
blade_tr_do_mount(mount_t mp, __unused vnode_t dev, __unused user_addr_t data, __unused vfs_context_t ctx)
{
	struct vnode_fsparam p = {0};
	int error;

	if (blade_tr_mount != NULL) {
		return EBUSY;
	}
	p.vnfs_mp = mp;
	p.vnfs_vtype = VDIR;
	p.vnfs_str = "blade-translator";
	p.vnfs_vops = blade_tr_ops;
	p.vnfs_markroot = 1;
	p.vnfs_flags = VNFS_NOCACHE | VNFS_CANTCACHE;
	if ((error = vnode_create(VNCREATE_FLAVOR, VCREATESIZE, &p, &blade_tr_root)) != 0) {
		return error;
	}
	vnode_settag(blade_tr_root, VT_OTHER);
	(void)vnode_ref(blade_tr_root);
	vnode_put(blade_tr_root);
	vfs_setflags(mp, MNT_RDONLY | MNT_LOCAL | MNT_DONTBROWSE);
	vfs_getnewfsid(mp);
	struct vfsstatfs *s = vfs_statfs(mp);
	s->f_bsize = PAGE_SIZE;
	s->f_iosize = PAGE_SIZE;
	s->f_blocks = blade_translator_size / PAGE_SIZE;
	strlcpy(s->f_mntfromname, "blade-translator", sizeof(s->f_mntfromname));
	blade_tr_mount = mp;
	return 0;
}
static int
blade_tr_do_unmount(mount_t mp, int flags, __unused vfs_context_t ctx)
{
	if (!(flags & MNT_FORCE)) {
		return EBUSY;
	}
	blade_tr_on = false;
	return vflush(mp, NULLVP, FORCECLOSE);
}
static int
blade_tr_do_root(__unused mount_t mp, vnode_t *vpp, __unused vfs_context_t ctx)
{
	const int error = vnode_getwithref(blade_tr_root);

	*vpp = error ? NULLVP : blade_tr_root;
	return error;
}
static int
blade_tr_do_getattr(__unused mount_t mp, struct vfs_attr *a, __unused vfs_context_t ctx)
{
	VFSATTR_RETURN(a, f_bsize, PAGE_SIZE);
	VFSATTR_RETURN(a, f_iosize, PAGE_SIZE);
	VFSATTR_RETURN(a, f_blocks, blade_translator_size / PAGE_SIZE);
	VFSATTR_RETURN(a, f_bfree, 0);
	VFSATTR_RETURN(a, f_bavail, 0);
	return 0;
}
static int
blade_tr_do_sync(__unused mount_t mp, __unused int wait, __unused vfs_context_t ctx)
{
	return 0;
}
static int
blade_tr_do_init(__unused struct vfsconf *c)
{
	return 0;
}
static struct vfsops blade_tr_vfsops = {.vfs_mount = blade_tr_do_mount, .vfs_unmount = blade_tr_do_unmount, .vfs_root = blade_tr_do_root,
	                                .vfs_getattr = blade_tr_do_getattr, .vfs_sync = blade_tr_do_sync, .vfs_init = blade_tr_do_init};

static voidpf
blade_tr_zalloc(__unused voidpf opaque, uInt items, uInt size)
{
	uint32_t *at = kalloc_data((vm_size_t)items * size + 16, Z_WAITOK_ZERO);

	if (at != NULL) {
		at[0] = items * size + 16;
	}
	return at != NULL ? (voidpf)(at + 4) : Z_NULL;
}
static void
blade_tr_zfree(__unused voidpf opaque, voidpf it)
{
	uint32_t *at = (uint32_t *)it - 4;

	kfree_data(at, at[0]);
}

/* Once, with the system volume there, before the first program starts (kern_exec.c, load_init_program). */
void
blade_translator_start(void)
{
	static struct vnodeopv_desc *descs[] = {__DECONST(struct vnodeopv_desc *, &blade_tr_op_desc)};
	struct vfs_fsentry fs = {.vfe_vfsops = &blade_tr_vfsops, .vfe_vopcnt = 1, .vfe_opvdescs = descs, .vfe_fsname = "bladetr",
		                 .vfe_flags = VFS_TBLTHREADSAFE | VFS_TBLNOTYPENUM | VFS_TBLLOCALVOL | VFS_TBLGENERICMNTARGS | VFS_TBL64BITREADY | VFS_TBLNOMACLABEL};
	z_stream z = {.zalloc = blade_tr_zalloc, .zfree = blade_tr_zfree, .next_in = __DECONST(Bytef *, blade_translator_pack), .avail_in = blade_translator_packed};
	const vm_size_t size = round_page(blade_translator_size);
	vfs_context_t ctx = vfs_context_kernel();
	const char *what = "unpacking";
	vfstable_t handle;
	vm_offset_t at = 0, nodes = 0;
	int wanted = 0, error = ENOMEM, r;

	if (!PE_parse_boot_argn("blade-translator", &wanted, sizeof(wanted)) || wanted != 1 || blade_tr_pack != NULL || blade_translator_size == 0) {
		return;
	}
	if (kmem_alloc(kernel_map, &at, size, KMA_DATA | KMA_ZERO, VM_KERN_MEMORY_FILE) != KERN_SUCCESS) {
		goto out;
	}
	z.next_out = (Bytef *)at;
	z.avail_out = blade_translator_size;
	if (inflateInit(&z) != Z_OK) {
		goto out;
	}
	r = inflate(&z, Z_FINISH);
	(void)inflateEnd(&z);
	if (r != Z_STREAM_END || z.avail_out != 0 || !blade_tf_valid((const uint8_t *)at, blade_translator_size)) {
		error = EIO;
		goto out;
	}
	if (kmem_alloc(kernel_map, &nodes, round_page(((const struct blade_tf_head *)at)->entries * sizeof(struct blade_tr_node)), KMA_ZERO,
	    VM_KERN_MEMORY_FILE) != KERN_SUCCESS) {
		goto out;
	}
	blade_tr_nodes = (struct blade_tr_node *)nodes;
	blade_tr_pack = (const uint8_t *)at;
	what = "adding the file system";
	if ((error = vfs_fsadd(&fs, &handle)) != 0) {
		goto out;
	}
	what = "mounting";
	if ((error = kernel_mount("bladetr", NULLVP, NULLVP, BLADE_TR_ON, NULL, 0, MNT_RDONLY | MNT_DONTBROWSE, KERNEL_MOUNT_NOAUTH, ctx)) != 0) {
		goto out;
	}
	what = "finding /usr/lib";
	if ((error = vnode_lookup("/usr/lib", 0, &blade_tr_lib, ctx)) != 0) {
		goto out;
	}
	(void)vnode_ref(blade_tr_lib);
	cache_purge(blade_tr_lib);
	vnode_put(blade_tr_lib);
	if ((error = vnode_lookup("/usr/libexec", 0, &blade_tr_libexec, ctx)) != 0) {
		goto out;
	}
	(void)vnode_ref(blade_tr_libexec);
	cache_purge(blade_tr_libexec);
	vnode_put(blade_tr_libexec);
	for (size_t k = 0; k < BLADE_TR_PLUGINS; k++) {
		char plugin[sizeof(blade_tr_d2d_in) + 32];
		snprintf(plugin, sizeof(plugin), "%s%s", blade_tr_plugins[k].in, blade_tr_plugins[k].file);
		if (blade_tf_find(blade_tr_pack, 0, plugin, strlen(plugin)) == NULL) {
			continue;
		}
		vnode_t vp = NULLVP;
		snprintf(plugin, sizeof(plugin), "/%s", blade_tr_plugins[k].in);
		plugin[strlen(plugin) - 1] = 0;
		const int missing = vnode_lookup(plugin, 0, &vp, ctx);  /* without it everything else goes on */
		if (missing == 0) {
			(void)vnode_ref(vp);
			cache_purge(vp);
			blade_tr_plugins[k].vp = vp;
			vnode_put(vp);
		}
		blade_tr_tell("blade-translator: %s %s (error %d)\n", blade_tr_plugins[k].what, missing ? "NOT given" : "given", missing);
	}
	char build[12] = "";
	if (PE_parse_boot_argn("blade-cryptexes", build, sizeof(build)) && build[0] != 0) {
		snprintf(blade_tr_cryptexes, sizeof(blade_tr_cryptexes), "Cryptexes-%s", build);
	}
	os_atomic_store(&blade_tr_on, true, release);
out:
	if (blade_tr_pack == NULL && at != 0) {
		kmem_free(kernel_map, at, size);
	}
	blade_tr_tell("blade-translator: %s (last step: %s, error %d)\n", blade_tr_on ? "on" : "OFF", what, error);
}

/*
 * Apple keeps the Intel library cache in the Rosetta part of macOS 27; dyld asks for it in the OS part. When a file of that name is not in
 * the OS part, the one in the Rosetta part next to it is given. 6.9 GB, so it stays on the disk, as Apple made it.
 */
static bool
blade_tr_cache_lookup(vnode_t dvp, vnode_t *vpp, struct componentname *cnp, int *error)
{
	static const char name[] = "dyld_shared_cache_x86_64", from[] = "/Cryptexes/OS/System/Library/dyld", to[] = "/Cryptexes/Rosetta/System/Library/dyld/";
	struct vnop_lookup_args a = {.a_desc = &vnop_lookup_desc, .a_dvp = dvp, .a_vpp = vpp, .a_cnp = cnp, .a_context = vfs_context_current()};
	int size = MAXPATHLEN;
	vnode_t vp = NULLVP;
	char *path;

	if (cnp->cn_nameiop != LOOKUP || cnp->cn_namelen < (int)sizeof(name) - 1 || strncmp(cnp->cn_nameptr, name, sizeof(name) - 1) != 0) {
		return false;
	}
	*error = (*dvp->v_op[vnop_lookup_desc.vdesc_offset])(&a);
	if (*error != ENOENT) {
		return true;
	}
	path = zalloc(ZV_NAMEI);
	if (vn_getpath(dvp, path, &size) == 0) {
		const size_t n = (size_t)size - 1, f = sizeof(from) - 1;
		if (n > f && strcmp(path + n - f, from) == 0 && n - f + sizeof(to) + (size_t)cnp->cn_namelen < MAXPATHLEN) {
			strlcpy(path + n - f, to, MAXPATHLEN - (n - f));
			strncat(path, cnp->cn_nameptr, (size_t)cnp->cn_namelen);
			if (vnode_lookup(path, VNODE_LOOKUP_NOFOLLOW, &vp, vfs_context_kernel()) == 0) {
				cache_purge_negatives(dvp);             /* "not there" must not be remembered */
				*vpp = vp;
				*error = 0;
			}
		}
	}
	zfree(ZV_NAMEI, path);
	return true;
}

/*
 * Two macOS versions on one disk share the Preboot volume, and both want its folder Cryptexes. blade-cryptexes=26C91: this one gets
 * Cryptexes-26C91 under that name. Without the folder the answer is "not there": never the other version's files.
 */
static bool
blade_tr_cryptex_lookup(vnode_t dvp, vnode_t *vpp, struct componentname *cnp, int *error)
{
	struct componentname other = *cnp;
	struct vnop_lookup_args a = {.a_desc = &vnop_lookup_desc, .a_dvp = dvp, .a_vpp = vpp, .a_cnp = &other, .a_context = vfs_context_current()};

	if (blade_tr_cryptexes[0] == 0 || cnp->cn_namelen != 9 || strncmp(cnp->cn_nameptr, "Cryptexes", 9) != 0 || !vnode_isvroot(dvp) ||
	    vnode_mount(dvp) == vnode_mount(rootvnode)) {
		return false;
	}
	const bool making = cnp->cn_nameiop == CREATE && (cnp->cn_flags & ISLASTCN);
	if (cnp->cn_nameiop != LOOKUP && (cnp->cn_flags & ISLASTCN) && !making) {
		*error = EPERM;                                 /* it is not renamed or removed under its other name */
		return true;
	}
	/* dyld makes the folder when it starts launchd, and goes on when it exists: a maker is only told whether it does */
	other.cn_nameiop = LOOKUP;
	other.cn_nameptr = blade_tr_cryptexes;
	other.cn_namelen = (int)strlen(blade_tr_cryptexes);
	other.cn_hash = 0;
	other.cn_flags &= ~MAKEENTRY;
	*error = (*dvp->v_op[vnop_lookup_desc.vdesc_offset])(&a);
	if (*error == ENOENT) {
		blade_tr_tell("blade-translator: %s is not on this volume\n", blade_tr_cryptexes);
		*error = making ? EPERM : ENOENT;
	}
	if (*error == 0 && *vpp != NULLVP) {            /* its path must read .../Cryptexes/...: programs are found by it */
		const char *name = vnode_getname(*vpp);
		const bool right = name != NULL && strcmp(name, "Cryptexes") == 0;
		if (name != NULL) {
			vnode_putname(name);
		}
		if (!right) {
			vnode_update_identity(*vpp, dvp, "Cryptexes", 9, 0, VNODE_UPDATE_PARENT | VNODE_UPDATE_NAME);
		}
	}
	return true;
}

/*
 * The same folder when it was not found by its path but by its number, or is asked for its own name: the disk says Cryptexes-26C91. Programs
 * make paths of that, and Safari, which lives in there, is known to macOS only as /System/Volumes/Preboot/Cryptexes/App/...
 * From build_path_with_parent and vnode_getattr. Takes no lock.
 */
const char *
blade_translator_name(const char *name)
{
	if (name != NULL && name[0] == 'C' && os_atomic_load(&blade_tr_on, acquire) && blade_tr_cryptexes[0] != 0 && strcmp(name, blade_tr_cryptexes) == 0) {
		return "Cryptexes";
	}
	return name;
}

/* From VNOP_LOOKUP, before the file system is asked. true: answered here. */
bool
blade_translator_lookup(vnode_t dvp, vnode_t *vpp, struct componentname *cnp, int *error)
{
	char path[sizeof(blade_tr_d2d_in) + 48];
	const struct blade_tf_entry *e;

	if (!os_atomic_load(&blade_tr_on, acquire) || (cnp->cn_flags & ISDOTDOT) || cnp->cn_namelen <= 0 || cnp->cn_namelen > 40) {
		return false;
	}
	const char *in = dvp == blade_tr_lib ? "usr/lib/" : dvp == blade_tr_libexec ? "usr/libexec/" : NULL;
	for (size_t k = 0; in == NULL && k < BLADE_TR_PLUGINS; k++) {
		if (dvp != NULLVP && dvp == blade_tr_plugins[k].vp) {
			in = blade_tr_plugins[k].in;
		}
	}
	if (in == NULL) {
		return blade_tr_cryptex_lookup(dvp, vpp, cnp, error) || blade_tr_cache_lookup(dvp, vpp, cnp, error);
	}
	const size_t n = strlen(in);
	memcpy(path, in, n);
	memcpy(path + n, cnp->cn_nameptr, (size_t)cnp->cn_namelen);
	if ((e = blade_tf_find(blade_tr_pack, 0, path, n + (size_t)cnp->cn_namelen)) == NULL) {
		return false;
	}
	if (cnp->cn_nameiop != LOOKUP && (cnp->cn_flags & ISLASTCN)) {
		*error = EROFS;
		return true;
	}
	*error = blade_tr_vnode(e, dvp, NULLVP, vpp);
	return true;
}

static int
blade_tr_make_read(void *ctx, uint64_t at, void *to, uint32_t size)
{
	int resid = 0;
	const int error = vn_rdwr(UIO_READ, (vnode_t)ctx, to, (int)size, (off_t)at, UIO_SYSSPACE, IO_UNIT | IO_NODELOCKED,
	    vfs_context_ucred(vfs_context_kernel()), &resid, current_proc());

	return error ? error : resid ? EIO : 0;
}
static void
blade_tr_make_sha256(const void *data, uint64_t size, uint8_t out[32])
{
	SHA256_CTX c;

	SHA256_Init(&c);
	SHA256_Update(&c, data, size);
	SHA256_Final(out, &c);
}
static int
blade_tr_make_sha384(const void *data, uint64_t size, uint8_t out[48])
{
	SHA384_CTX c;

	SHA384_Init(&c);
	SHA384_Update(&c, data, size);
	SHA384_Final(out, &c);
	return 0;
}
static void *
blade_tr_make_alloc(uint64_t size)
{
	return kalloc_data((vm_size_t)size, Z_WAITOK);
}
static void
blade_tr_make_free(void *p, uint64_t size)
{
	kfree_data(p, (vm_size_t)size);
}

/*
 * The slice of a program that is not on the list, made now; its vnode with an iocount. page: the program's first page. It is marked like a
 * deleted file that is still open: when the last process that uses it ends, it is reclaimed. So it holds neither memory nor the program's
 * volume. Two processes that start at the same moment may have one each; they are equal.
 */
static int
blade_tr_make(vnode_t own, vnode_t dir, const uint8_t *page, uint64_t size, const char *path, uint32_t path_len, vnode_t *vpp)
{
	struct btm_io io = {.ctx = own, .read = blade_tr_make_read, .sha256 = blade_tr_make_sha256, .sha384 = blade_tr_make_sha384,
		            .alloc = blade_tr_make_alloc, .free = blade_tr_make_free};
	struct vnode_fsparam p = {0};
	struct componentname cn = {0};
	struct vnode_attr va;
	struct blade_tr_node *n;
	uint8_t *pack = NULL;
	uint64_t pack_size = 0;
	uint32_t at = path_len;
	vm_offset_t room = 0;
	int error;

	if ((error = btm_make_pack(&io, page, size, path, path_len, &pack, &pack_size)) != 0) {
		return 1000 + error;                            /* BTM_E_* */
	}
	VATTR_INIT(&va);
	VATTR_WANTED(&va, va_fsid);
	VATTR_WANTED(&va, va_fileid);
	if ((error = vnode_getattr(own, &va, vfs_context_kernel())) != 0) {
		kfree_data(pack, pack_size);
		return error;
	}
	if (kmem_alloc(kernel_map, &room, PAGE_SIZE, KMA_KOBJECT | KMA_ZERO, VM_KERN_MEMORY_FILE) != KERN_SUCCESS) {
		kfree_data(pack, pack_size);
		return ENOMEM;
	}
	n = (struct blade_tr_node *)room;
	n->pack = pack;
	n->made = pack_size;
	n->e = blade_tf_entries(pack);
	n->own = own;
	n->own_vid = vnode_vid(own);
	n->fsid = va.va_fsid;
	n->fileid = va.va_fileid;
	while (at && path[at - 1] != '/') {
		at--;
	}
	cn.cn_nameptr = __DECONST(char *, path + at);
	cn.cn_namelen = (int)(path_len - at);
	p.vnfs_mp = blade_tr_mount;
	p.vnfs_vtype = VREG;
	p.vnfs_str = "blade-translator";
	p.vnfs_dvp = dir;
	p.vnfs_fsnode = n;
	p.vnfs_vops = blade_tr_ops;
	p.vnfs_filesize = (off_t)blade_tf_size(n->e);
	p.vnfs_cnp = &cn;
	p.vnfs_flags = VNFS_NOCACHE | VNFS_CANTCACHE;
	lck_mtx_lock(&blade_tr_lock);
	LIST_INSERT_HEAD(&blade_tr_list, n, next);
	lck_mtx_unlock(&blade_tr_lock);
	*vpp = NULLVP;
	if ((error = vnode_create(VNCREATE_FLAVOR, VCREATESIZE, &p, vpp)) != 0) {
		lck_mtx_lock(&blade_tr_lock);
		LIST_REMOVE(n, next);
		lck_mtx_unlock(&blade_tr_lock);
		kfree_data(pack, pack_size);
		kmem_free(kernel_map, (vm_offset_t)n, PAGE_SIZE);
		return error;
	}
	n->vp = *vpp;
	vnode_settag(*vpp, VT_OTHER);
	(void)vnode_recycle(*vpp);
	return 0;
}

/*
 * exec_activate_image has the program (iocount in ip_vp, permissions checked) and its first page. If it is ARM-only, ip_vp becomes the
 * slice's file, from the list or made now, and the page is read again from there. The iocount moves with it.
 */
void
blade_translator_begin(struct image_params *imgp)
{
	const struct blade_tf_entry *e = NULL;
	struct blade_tr_node *n;
	vnode_t own = imgp->ip_vp, dir, vp = NULLVP;
	char *path;
	int size = MAXPATHLEN;

	if (!os_atomic_load(&blade_tr_on, acquire) || vnode_mount(own) == blade_tr_mount) {
		return;
	}
	if (imgp->ip_px_sa != NULL) {                           /* "start the ARM part": translated, or the Intel part of a program with both */
		struct _posix_spawnattr *psa = (struct _posix_spawnattr *)imgp->ip_px_sa;
		if (psa->psa_binprefs[0] == CPU_TYPE_ARM64) {
			psa->psa_binprefs[0] = CPU_TYPE_ANY;
		}
	}
	if (!blade_tf_arm_only((const uint8_t *)imgp->ip_vdata, PAGE_SIZE)) {
		return;
	}
	path = zalloc(ZV_NAMEI);
	if (vn_getpath(own, path, &size) != 0) {
		size = 0;
	} else if (size > 2) {
		e = blade_tf_find(blade_tr_pack, 1, path + 1, (uint64_t)size - 2);
	}
	if (e != NULL && e->own_size != 0 && e->own_size != imgp->ip_vattr->va_data_size) {
		e = NULL;                                       /* another version of the program */
	}
	/* past 1 GiB the two signatures would overlap */
	if (size > 2 && path[0] == '/' && imgp->ip_vattr->va_data_size < BLADE_TF_SLICE && (dir = vnode_getparent(own)) != NULLVP) {
		int error = e != NULL ? blade_tr_vnode(e, dir, own, &vp) : ESTALE;
		if (error == ESTALE) {                          /* not on the list, or the file was replaced by an equal one */
			vp = NULLVP;
			error = blade_tr_make(own, dir, (const uint8_t *)imgp->ip_vdata, imgp->ip_vattr->va_data_size, path + 1, (uint32_t)size - 2, &vp);
			if (!error && os_atomic_inc(&blade_tr_made, relaxed) <= 20) {
				blade_tr_tell("blade-translator: made the Intel part of %s\n", path);
			}
		}
		vnode_put(dir);
		if (error) {
			if (os_atomic_inc(&blade_tr_refused, relaxed) <= 50) {
				blade_tr_tell("blade-translator: %s cannot start (%d)\n", path, error);
			}
			vp = NULLVP;
		}
	}
	zfree(ZV_NAMEI, path);
	if (vp == NULLVP) {
		return;
	}
	n = blade_tr_node_of(vp);
	e = n->e;
	memcpy(imgp->ip_vdata, blade_tr_data(n->pack, e), PAGE_SIZE);
	imgp->ip_vp = vp;
	imgp->ip_vattr->va_data_size = blade_tf_size(e);        /* exec_fat_imgact and load_machfile check the slice's place against it */
	vnode_put(own);
	if (os_atomic_inc(&blade_tr_started, relaxed) <= 3) {
		blade_tr_tell("blade-translator: %s starts with its Intel part\n", blade_tr_path(n->pack, e));
	}
}

/* The slice is loaded: the process gets Apple's file back, with the slice's signature (its entitlements) attached to it. */
int
blade_translator_end(struct image_params *imgp)
{
	vnode_t vp = imgp->ip_vp, own;
	struct cs_blob *blob, *had, *mine;
	int error;

	if (blade_tr_mount == NULL || vnode_mount(vp) != blade_tr_mount) {
		return 0;
	}
	struct blade_tr_node *n = blade_tr_node_of(vp);
	const struct blade_tf_entry *e = n->e;
	own = n->own;
	if (e->kind != BLADE_TF_STUB) {                         /* /usr/libexec/hao itself */
		return 0;
	}
	if ((error = n->made ? vnode_getwithvid(own, n->own_vid) : vnode_getwithref(own)) != 0) {
		return error;
	}
	had = ubc_cs_blob_get(own, (cpu_type_t)e->cpu, (cpu_subtype_t)(e->subcpu & ~CPU_SUBTYPE_MASK), BLADE_TF_SLICE);
	mine = ubc_cs_blob_get(vp, (cpu_type_t)e->cpu, (cpu_subtype_t)(e->subcpu & ~CPU_SUBTYPE_MASK), BLADE_TF_SLICE);
	if (n->made && had != NULL && (mine == NULL || memcmp(csblob_get_cdhash(had), csblob_get_cdhash(mine), CS_CDHASH_LEN) != 0)) {
		vnode_put(own);                                 /* the file was overwritten while it ran: never with the old one's rights */
		return EBADEXEC;
	}
	if (had == NULL) {
		vm_size_t size = e->sign_size;
		vm_address_t copy = 0;
		if (ubc_cs_blob_allocate(&copy, &size) != KERN_SUCCESS) {
			vnode_put(own);
			return ENOMEM;
		}
		memcpy((void *)copy, blade_tr_data(n->pack, e) + BLADE_TF_PAGE + e->sign_at, e->sign_size);
		error = ubc_cs_blob_add(own, PLATFORM_MACOS, (cpu_type_t)e->cpu, (cpu_subtype_t)e->subcpu, BLADE_TF_SLICE, &copy, e->sign_size, imgp, 0, &blob,
		    CS_BLOB_ADD_ALLOW_MAIN_BINARY);
		if (error) {
			if (copy != 0) {
				ubc_cs_blob_deallocate(copy, size);
			}
			vnode_put(own);
			blade_tr_tell("blade-translator: the signature was refused (%d)\n", error);
			return error;
		}
	}
	imgp->ip_vp = own;
	vnode_put(vp);
	return 0;
}

/*
 * csops: where a running program starts in its file, and its fingerprint. macOS's Security framework opens the file at that place. The slice
 * is not in Apple's file, so everything that checks a program (authd, tccd, secinitd) refused these. They get the place and the fingerprint
 * of Apple's own part, which is what the program is made from. The kernel itself keeps using the slice's signature.
 */
bool
blade_translator_own(vnode_t text, off_t *offset, uint8_t *hash, uint8_t *kind)
{
	const struct blade_tf_entry *e = NULL;
	struct blade_tr_node *n;
	struct blade_tf_entry made;
	char *path;
	int size = MAXPATHLEN;

	if (*offset != BLADE_TF_SLICE || text == NULLVP || !os_atomic_load(&blade_tr_on, acquire)) {
		return false;
	}
	lck_mtx_lock(&blade_tr_lock);
	LIST_FOREACH(n, &blade_tr_list, next) {
		if (n->own == text && n->own_vid == vnode_vid(text)) {
			made = *n->e;
			e = &made;
			break;
		}
	}
	lck_mtx_unlock(&blade_tr_lock);
	if (e != NULL) {
		goto found;
	}
	path = zalloc(ZV_NAMEI);
	if (vnode_getwithref(text) == 0) {
		if (vn_getpath(text, path, &size) == 0 && size > 2) {
			e = blade_tf_find(blade_tr_pack, 1, path + 1, (uint64_t)size - 2);
		}
		vnode_put(text);
	}
	zfree(ZV_NAMEI, path);
	if (e == NULL || e->own_size == 0) {
		return false;
	}
found:
	*offset = (off_t)e->arm_at;
	if (hash != NULL) {
		memcpy(hash, e->arm_hash, sizeof(e->arm_hash));
		*kind = (uint8_t)e->arm_hash_kind;
	}
	return true;
}

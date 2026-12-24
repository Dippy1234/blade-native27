/*
 * Puts the graphics driver and its check into macOS: /Library on the Data volume, before launchd reads its folder of
 * programs to start. Once for each version (tools/gpu_payload.py); a file called "version" is written last. No file but
 * these is touched.
 */
#include <libkern/zlib.h>
struct blade_gpu_file { const char *path; const unsigned char *data; uint32_t packed, size; mode_t mode; };
#include "gpu_payload.h"

static voidpf
blade_zalloc(__unused voidpf opaque, uInt items, uInt size)
{
	uint32_t *at = kalloc_data((vm_size_t)items * size + 16, Z_WAITOK_ZERO);
	if (at) {
		at[0] = items * size + 16;
	}
	return at ? (voidpf)(at + 4) : Z_NULL;
}

static void
blade_zfree(__unused voidpf opaque, voidpf it)
{
	uint32_t *at = (uint32_t *)it - 4;
	kfree_data(at, at[0]);
}

static int
blade_gpu_write(const struct blade_gpu_file *f, vfs_context_t ctx)
{
	enum { PART = 1 << 20 };
	uint8_t *part = kalloc_data(PART, Z_WAITOK);
	z_stream z = {.zalloc = blade_zalloc, .zfree = blade_zfree, .next_in = __DECONST(Bytef *, f->data), .avail_in = f->packed};
	struct vnode_attr va;
	vnode_t file = NULLVP;
	off_t at = 0;
	int error = part ? 0 : ENOMEM, r = Z_OK;

	if (!error && inflateInit(&z) != Z_OK) {
		kfree_data(part, PART);
		return ENOMEM;
	}
	if (!error && (error = vnode_open(f->path, O_CREAT | FWRITE | O_NOFOLLOW, f->mode, 0, &file, ctx)) == 0) {
		error = vnode_setsize(file, 0, 0, ctx);
	}
	while (!error && r == Z_OK) {
		z.next_out = part;
		z.avail_out = PART;
		r = inflate(&z, Z_NO_FLUSH);
		if (r != Z_OK && r != Z_STREAM_END) {
			error = EIO;
		} else if (z.avail_out != PART) {
			error = vn_rdwr(UIO_WRITE, file, (caddr_t)part, (int)(PART - z.avail_out), at, UIO_SYSSPACE, IO_NOAUTH,
			    vfs_context_ucred(ctx), NULL, vfs_context_proc(ctx));
			at += PART - z.avail_out;
		}
	}
	if (!error && at != f->size) {
		error = EIO;
	}
	if (!error) {
		VATTR_INIT(&va);
		VATTR_SET(&va, va_uid, 0);
		VATTR_SET(&va, va_gid, 0);
		VATTR_SET(&va, va_mode, f->mode);
		error = vnode_setattr(file, &va, ctx);
	}
	if (file != NULLVP) {
		vnode_close(file, FWRITE, ctx);
	}
	if (part) {
		(void)inflateEnd(&z);
		kfree_data(part, PART);
	}
	return error;
}

/* At every program start until the Data volume is there. */
static void
blade_gpu_install(void)
{
	static const char version[] = BLADE_GPU_VERSION, mark[] = BLADE_GPU_FOLDER "/version";
	static uint32_t state;
	vfs_context_t ctx = vfs_context_kernel();
	char have[sizeof(version)] = "";
	vnode_t it = NULLVP;
	int error, i = 0;

	if (state || vnode_lookup("/System/Volumes/Data/Library/Application Support", 0, &it, ctx) != 0) {
		return;
	}
	const bool ready = vnode_mount(it) != vnode_mount(rootvnode) && !vnode_vfsisrdonly(it);
	vnode_put(it);
	if (!ready || __atomic_exchange_n(&state, 1, __ATOMIC_SEQ_CST)) {
		return;
	}
	if (vnode_open(mark, FREAD | O_NOFOLLOW, 0, 0, &it, ctx) == 0) {
		(void)vn_rdwr(UIO_READ, it, have, sizeof(version) - 1, 0, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), NULL, vfs_context_proc(ctx));
		vnode_close(it, FREAD, ctx);
	}
	if (memcmp(have, version, sizeof(version)) == 0) {
		blade_say("blade-gpu-files: there already\n");
		return;
	}
	/* No longer the old version: power gone in the middle must not leave its mark on half-written files (an older kernel would trust it). */
	error = have[0] ? blade_account_item(mark, "-", 1, 0, 0, 0644, false, ctx) : 0;
	for (int k = 0; k < (int)(sizeof(blade_gpu_folders) / sizeof(blade_gpu_folders[0])) && !error; k++) {
		if (vnode_lookup(blade_gpu_folders[k], VNODE_LOOKUP_NOFOLLOW, &it, ctx) == 0) {
			vnode_put(it);
		} else {
			error = blade_account_item(blade_gpu_folders[k], NULL, 0, 0, 0, 0755, true, ctx);
		}
	}
	for (; i < (int)(sizeof(blade_gpu_files) / sizeof(blade_gpu_files[0])) && !error; i++) {
		error = blade_gpu_write(&blade_gpu_files[i], ctx);
	}
	if (!error) {
		error = blade_account_item(mark, version, sizeof(version) - 1, 0, 0, 0644, false, ctx);
	}
	blade_say("blade-gpu-files: %s (%d files, error %d)\n", error ? "NOT installed" : "installed", i, error);
}

/* Make one folder or file of an account, with its owner and mode. Used by vm_account.inc and account.inc. */
static int
blade_account_folder(const char *path, vnode_t *made, vfs_context_t ctx)
{
	struct nameidata nd;
	struct vnode_attr va;
	int error;

	NDINIT(&nd, CREATE, OP_MKDIR, LOCKPARENT, UIO_SYSSPACE, CAST_USER_ADDR_T(path), ctx);
	nd.ni_cnd.cn_flags |= WILLBEDIR;
	if ((error = namei(&nd)) != 0) {
		return error;
	}
	*made = nd.ni_vp;
	if (*made == NULLVP) {
		VATTR_INIT(&va);
		VATTR_SET(&va, va_type, VDIR);
		VATTR_SET(&va, va_mode, 0700);
		error = vn_create(nd.ni_dvp, made, &nd, &va, 0, 0, NULL, ctx);
	}
	nameidone(&nd);
	vnode_put(nd.ni_dvp);
	return error;
}

static int
blade_account_item(const char *path, const void *data, int size, uid_t uid, gid_t gid, mode_t mode, bool folder,
    vfs_context_t ctx)
{
	struct vnode_attr va;
	vnode_t file = NULLVP;
	int error;

	if (folder) {
		error = blade_account_folder(path, &file, ctx);
	} else {
		error = vnode_open(path, O_CREAT | O_TRUNC | FWRITE, 0600, 0, &file, ctx);
	}
	if (error == 0 && size) {
		error = vn_rdwr(UIO_WRITE, file, __DECONST(caddr_t, data), size, 0, UIO_SYSSPACE, IO_NOAUTH,
		    vfs_context_ucred(ctx), NULL, vfs_context_proc(ctx));
	}
	if (error == 0) {
		VATTR_INIT(&va);
		VATTR_SET(&va, va_uid, uid);
		VATTR_SET(&va, va_gid, gid);
		VATTR_SET(&va, va_mode, mode);
		error = vnode_setattr(file, &va, ctx);
	}
	if (file != NULLVP) {
		if (folder) {
			vnode_put(file);
		} else {
			vnode_close(file, FWRITE, ctx);
		}
	}
	return error;
}

/*
 * Spotlight's two helpers call a method that no Intel library of 27.3.1 has, and die of it again and again. spotlight/missing.m
 * has the method; dyld loads it into these two programs, and only when the file is there, root's, and nobody else's to change.
 * Without the file they start as Apple made them. Off: boot argument blade-spotlight=0.
 */
#define BLADE_SPOT_FILE "/Library/Application Support/BladeGPU/SpotlightMissing.dylib"
#define BLADE_SPOT_ENV "DYLD_INSERT_LIBRARIES=" BLADE_SPOT_FILE
static bool
blade_spot_wanted(const char *path)
{
	static const char key[] = "executable_path=";         /* exec_save_path writes it in front of the path */
	static const char folder[] = "/System/Library/Frameworks/CoreServices.framework/";
	const char *base;
	int on = 1;

	if (path == NULL || strncmp(path, key, sizeof(key) - 1) != 0) {
		return false;
	}
	path += sizeof(key) - 1;
	if (strncmp(path, folder, sizeof(folder) - 1) != 0 || (base = strrchr(path, '/')) == NULL ||
	    (strcmp(base, "/corespotlightd") != 0 && strcmp(base, "/managedcorespotlightd") != 0)) {
		return false;
	}
	return !PE_parse_boot_argn("blade-spotlight", &on, sizeof(on)) || on != 0;
}

static bool
blade_spot_file(void)
{
	struct vnode_attr va;
	vnode_t file;
	bool good;

	if (vnode_open(BLADE_SPOT_FILE, FREAD | O_NOFOLLOW, 0, 0, &file, vfs_context_kernel()) != 0) {
		return false;
	}
	VATTR_INIT(&va);
	VATTR_WANTED(&va, va_uid);
	VATTR_WANTED(&va, va_mode);
	good = vnode_isreg(file) && vnode_getattr(file, &va, vfs_context_kernel()) == 0 && va.va_uid == 0 && (va.va_mode & (S_IWGRP | S_IWOTH)) == 0;
	vnode_close(file, FREAD, vfs_context_kernel());
	return good;
}

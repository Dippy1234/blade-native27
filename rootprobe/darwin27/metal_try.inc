/*
 * May macOS draw its desktop with the GPU this time? A file on the Data volume holds this kernel's UUID from before the
 * first try until a shutdown from the menu. Found again at the next start, the screen was of no use then: that start draws
 * in software, and the one after it tries again. A new kernel always tries. Included in kern_exec.c.
 */
#define BLADE_METAL_MARK "/System/Volumes/Data/private/var/db/blade-metal-try"
extern uuid_string_t kernel_uuid_string;
static bool blade_metal_trying;

static int
blade_metal_mark(const char *text)
{
	vfs_context_t ctx = vfs_context_kernel();
	char line[sizeof(uuid_string_t)] = "";
	vnode_t file = NULLVP;

	strlcpy(line, text, sizeof(line));
	int error = vnode_open(BLADE_METAL_MARK, O_CREAT | FWRITE | O_NOFOLLOW, 0600, 0, &file, ctx);
	if (error) {
		return error;
	}
	error = vn_rdwr(UIO_WRITE, file, line, sizeof(line), 0, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), NULL, vfs_context_proc(ctx));
	if (!error) {
		error = VNOP_FSYNC(file, MNT_WAIT, ctx);
		(void)VNOP_IOCTL(file, F_FULLFSYNC, (caddr_t)NULL, 0, ctx);
	}
	vnode_close(file, FWRITE, ctx);
	return error;
}

static bool
blade_metal_may(void)
{
	vfs_context_t ctx = vfs_context_kernel();
	char line[sizeof(uuid_string_t)] = "";
	uint32_t wanted = 1;
	vnode_t file = NULLVP;

	PE_parse_boot_argn("blade-metal", &wanted, sizeof(wanted));
	if (!wanted) {
		return false;
	}
	if (vnode_open(BLADE_METAL_MARK, FREAD | O_NOFOLLOW, 0, 0, &file, ctx) == 0) {
		(void)vn_rdwr(UIO_READ, file, line, sizeof(line) - 1, 0, UIO_SYSSPACE, IO_NOAUTH, vfs_context_ucred(ctx), NULL, vfs_context_proc(ctx));
		vnode_close(file, FREAD, ctx);
	}
	const bool failed = strncmp(line, kernel_uuid_string, sizeof(line)) == 0;
	const int error = blade_metal_mark(failed ? "software this time" : kernel_uuid_string);
	blade_say("blade-metal: %s (mark %d)\n", failed ? "the last try did not end in a shutdown, drawing in software" : "trying", error);
	blade_metal_trying = !failed && !error;         /* no mark, no way back: then not at all */
	return blade_metal_trying;
}

/* A shutdown or restart that a program asked for: the screen was usable. */
void blade_metal_good(void);
void
blade_metal_good(void)
{
	if (blade_metal_trying) {
		blade_say("blade-metal: good, the next start uses it too (%d)\n", blade_metal_mark("good"));
	}
}

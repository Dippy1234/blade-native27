/*
 * Code that was translated ahead (/Library/Apple/usr/lib/hao/aot) and system services. To map such a file as code, AMFI asks amfid.
 * amfid is an ARM program itself: when its own file was ready, it asked itself and waited for ever, and logd and everything that
 * writes a log line waited with it. So every second start stood still (found 27 Dec 2026; the first one after a new translator has
 * no files that fit). Now only programs of a logged-in user may map these files; everybody else gets EACCES before AMFI is asked,
 * and the translator copies the blocks in, as it does without a signature. Not EPERM: then it would add the signature and ask again.
 * Included in security/mac_file.c after safari_gpu.inc.
 */
extern char *proc_name_address(void *p);
#define BLADE_READY "/Library/Apple/usr/lib/hao/aot/"
#define BLADE_USERS 500                 /* the first account of a person */

static bool
blade_ready_path(const char *path)
{
	static const char data[] = "/System/Volumes/Data";
	if (strncmp(path, data, sizeof(data) - 1) == 0) {
		path += sizeof(data) - 1;
	}
	return strncmp(path, BLADE_READY, sizeof(BLADE_READY) - 1) == 0;
}

static bool
blade_ready_refused(struct ucred *cred, struct fileglob *fg, int prot)
{
	static bool said;
	bool ready = false;
	if ((prot & PROT_EXEC) == 0 || kauth_cred_getuid(cred) >= BLADE_USERS || FILEGLOB_DTYPE(fg) != DTYPE_VNODE) {
		return false;
	}
	struct vnode *vp = (struct vnode *)fg_get_data(fg);
	if (vp == NULL || vnode_getwithref(vp) != 0) {
		return false;
	}
	char *path = zalloc(ZV_NAMEI);
	int length = MAXPATHLEN;
	if (vnode_isreg(vp) && vn_getpath(vp, path, &length) == 0) {
		ready = blade_ready_path(path);
	}
	zfree(ZV_NAMEI, path);
	vnode_put(vp);
	if (ready && !said) {
		said = true;
		blade_say("blade-ready: system services copy their prepared code, first %s\n", proc_name_address(current_proc()));
	}
	return ready;
}


/*
 * Safari draws and decodes video in com.apple.WebKit.GPU. Its sandbox may read /Library/GPUBundles but not run code from there, as Apple's own
 * graphics drivers are in /System. So it had no Metal. Two exceptions, for that one program (Apple's platform binary) and nothing else:
 * run code from our driver's folder (files of root that nobody else can write), and open our graphics service.
 * Only an answer that was "no" is looked at; writable mappings stay refused. Included in security/mac_file.c.
 */
#include <sys/proc.h>
#include <sys/codesign.h>
#include <sys/mman.h>
#include <sys/vnode_internal.h>
#include <sys/file_internal.h>
extern void blade_say(const char *format, ...);
extern const char *cs_identity_get(proc_t p);
extern bool blade_is_gpu_service(void *object);                 /* blade_gpu.inc */
#define BLADE_DRIVER "/Library/GPUBundles/BladeMetal.bundle/Contents/"

static bool
blade_safari_gpu(void)
{
	static const char want[] = "com.apple.WebKit.GPU";
	proc_t p = current_proc();
	const char *name = p && csproc_get_platform_binary(p) ? cs_identity_get(p) : NULL;
	return name && strncmp(name, want, sizeof(want)) == 0;
}

static int
blade_driver_map(struct fileglob *fg, int prot, int error)
{
	static const char data[] = "/System/Volumes/Data";
	if (error == 0 || (prot & (PROT_EXEC | PROT_WRITE)) != PROT_EXEC || !blade_safari_gpu() || FILEGLOB_DTYPE(fg) != DTYPE_VNODE) {
		return error;
	}
	struct vnode *vp = (struct vnode *)fg_get_data(fg);
	if (vp == NULL || vnode_getwithref(vp) != 0) {
		return error;
	}
	char *path = zalloc(ZV_NAMEI);
	int length = MAXPATHLEN;
	struct vnode_attr va;
	VATTR_INIT(&va);
	VATTR_WANTED(&va, va_uid);
	VATTR_WANTED(&va, va_mode);
	if (vnode_isreg(vp) && vn_getpath(vp, path, &length) == 0 && vnode_getattr(vp, &va, vfs_context_current()) == 0 &&
	    VATTR_IS_SUPPORTED(&va, va_uid) && VATTR_IS_SUPPORTED(&va, va_mode)) {
		const char *at = strncmp(path, data, sizeof(data) - 1) == 0 ? path + sizeof(data) - 1 : path;
		if (va.va_uid == 0 && (va.va_mode & (S_IWGRP | S_IWOTH)) == 0 && strncmp(at, BLADE_DRIVER, sizeof(BLADE_DRIVER) - 1) == 0) {
			blade_say("blade-safari: runs %s\n", at + sizeof(BLADE_DRIVER) - 1);
			error = 0;
		} else {
			blade_say("blade-safari: may not run %s (%d)\n", path, error);
		}
	}
	zfree(ZV_NAMEI, path);
	vnode_put(vp);
	return error;
}

int blade_driver_open(void *service, int error);
int
blade_driver_open(void *service, int error)
{
	return error != 0 && blade_is_gpu_service(service) && blade_safari_gpu() ? 0 : error;
}

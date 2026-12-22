/* Stands between the plug-in's own copy of Mesa and IOKit: that copy sees the video engine too. Everything else goes straight through.
 * The kernel lists the engine for everybody only with blade-video=2, but gives a queue to who asks. No other library uses this file. */
#include <IOKit/IOKitLib.h>
#include <dlfcn.h>
#include <errno.h>
#include <string.h>
#include "drm-uapi/xe_drm.h"
typedef kern_return_t scalar(mach_port_t, uint32_t, const uint64_t *, uint32_t, uint64_t *, uint32_t *);
static scalar *real(void)
{
	static scalar *f;
	if (!f) { void *k = dlopen("/System/Library/Frameworks/IOKit.framework/Versions/A/IOKit", RTLD_LAZY | RTLD_FIRST); f = k ? (scalar *)dlsym(k, "IOConnectCallScalarMethod") : NULL; }
	return f;
}
__attribute__((visibility("default"))) kern_return_t
IOConnectCallScalarMethod(mach_port_t c, uint32_t selector, const uint64_t *in, uint32_t nin, uint64_t *out, uint32_t *nout)
{
	scalar *f = real();
	if (!f) return KERN_FAILURE;
	struct drm_xe_device_query *q = selector == 0 && nin == 2 && in[0] == (DRM_IOCTL_XE_DEVICE_QUERY & 0xff) ? (void *)(uintptr_t)in[1] : NULL;
	struct { uint32_t n, pad; struct drm_xe_engine e[2]; } *a;
	if (!q || q->query != DRM_XE_DEVICE_QUERY_ENGINES) return f(c, selector, in, nin, out, nout);
	const uint32_t given = q->size;
	const uint64_t to = q->data;
	if (given && given != sizeof(*a)) return f(c, selector, in, nin, out, nout);
	if (given) q->size = sizeof(*a) - sizeof(struct drm_xe_engine);
	kern_return_t kr = f(c, selector, in, nin, out, nout);
	if (kr == KERN_SUCCESS && out[0] == 0 && (given || q->size == sizeof(*a) - sizeof(struct drm_xe_engine))) {      /* a kernel that lists both is left alone */
		if (given && (a = (void *)(uintptr_t)to)->n == 1) {
			a->n = 2;
			memset(&a->e[1], 0, sizeof(a->e[1]));
			a->e[1].instance.engine_class = DRM_XE_ENGINE_CLASS_VIDEO_DECODE;
		}
		q->size = sizeof(*a);
	}
	return kr;
}

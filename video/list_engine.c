/* For tests: Mesa in this program sees the video engine too. The kernel lists it only with blade-video=2, but gives a queue to who asks.
 * Put in front with DYLD_INSERT_LIBRARIES. Changes the answer to one question (which engines are there), nothing else. */
#include <IOKit/IOKitLib.h>
#include <errno.h>
#include <string.h>
#include "drm-uapi/xe_drm.h"
static kern_return_t
call(mach_port_t c, uint32_t selector, const uint64_t *in, uint32_t nin, uint64_t *out, uint32_t *nout)
{
	struct drm_xe_device_query *q = selector == 0 && nin == 2 && in[0] == (DRM_IOCTL_XE_DEVICE_QUERY & 0xff) ? (void *)(uintptr_t)in[1] : NULL;
	struct { uint32_t n, pad; struct drm_xe_engine e[2]; } *a;
	if (!q || q->query != DRM_XE_DEVICE_QUERY_ENGINES)
		return IOConnectCallScalarMethod(c, selector, in, nin, out, nout);
	const uint32_t given = q->size;
	const uint64_t to = q->data;
	if (given && given != sizeof(*a)) { out[0] = EINVAL; return KERN_SUCCESS; }
	if (given) q->size = sizeof(*a) - sizeof(struct drm_xe_engine);
	kern_return_t kr = IOConnectCallScalarMethod(c, selector, in, nin, out, nout);
	if (kr == KERN_SUCCESS && out[0] == 0) {
		if (given && (a = (void *)(uintptr_t)to)->n == 1) {
			a->n = 2;
			memset(&a->e[1], 0, sizeof(a->e[1]));
			a->e[1].instance.engine_class = DRM_XE_ENGINE_CLASS_VIDEO_DECODE;
		}
		q->size = sizeof(*a);
	}
	return kr;
}
__attribute__((used, section("__DATA,__interpose"))) static struct { const void *now, *was; } swap[] = {{(void *)call, (void *)IOConnectCallScalarMethod}};

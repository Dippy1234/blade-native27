/* SPDX-License-Identifier: MIT */
/*
 * The part of libdrm's xf86drm.h that Mesa's Intel driver uses, for macOS on the Blade. bladedrm.c hands the calls to our
 * kernel's BladeGPU service. After the owner's xnulinux gpu/xnu-drm/darwin/xf86drm.h.
 */
#ifndef BLADE_XF86DRM_H
#define BLADE_XF86DRM_H
#include <stdint.h>
#include <stddef.h>
#include "drm-uapi/drm.h"
#ifdef __cplusplus
extern "C" {
#endif

#define DRM_NODE_PRIMARY 0
#define DRM_NODE_CONTROL 1
#define DRM_NODE_RENDER 2
#define DRM_NODE_MAX 3
#define DRM_BUS_PCI 0
#define DRM_BUS_USB 1
#define DRM_BUS_PLATFORM 2
#define DRM_BUS_HOST1X 3

typedef struct _drmVersion {
	int version_major, version_minor, version_patchlevel;
	int name_len; char *name;
	int date_len; char *date;
	int desc_len; char *desc;
} drmVersion, *drmVersionPtr;

typedef struct _drmPciBusInfo { uint16_t domain; uint8_t bus, dev, func; } drmPciBusInfo, *drmPciBusInfoPtr;
typedef struct _drmPciDeviceInfo {
	uint16_t vendor_id, device_id, subvendor_id, subdevice_id;
	uint8_t revision_id;
} drmPciDeviceInfo, *drmPciDeviceInfoPtr;
typedef struct _drmPlatformBusInfo { char fullname[512]; } drmPlatformBusInfo, *drmPlatformBusInfoPtr;
typedef struct _drmPlatformDeviceInfo { char **compatible; } drmPlatformDeviceInfo, *drmPlatformDeviceInfoPtr;

typedef struct _drmDevice {
	char **nodes;
	int available_nodes;
	int bustype;
	union { drmPciBusInfoPtr pci; drmPlatformBusInfoPtr platform; } businfo;
	union { drmPciDeviceInfoPtr pci; drmPlatformDeviceInfoPtr platform; } deviceinfo;
} drmDevice, *drmDevicePtr;

int drmIoctl(int fd, unsigned long request, void *arg);
int drmGetDevices2(uint32_t flags, drmDevicePtr devices[], int max_devices);
void drmFreeDevices(drmDevicePtr devices[], int count);
drmVersionPtr drmGetVersion(int fd);
void drmFreeVersion(drmVersionPtr v);
#define DRM_DEVICE_GET_PCI_REVISION 1
void drmFreeDevice(drmDevicePtr *device);
int drmGetDevice2(int fd, uint32_t flags, drmDevicePtr *device);
int drmDevicesEqual(drmDevicePtr a, drmDevicePtr b);
int drmSyncobjQuery2(int fd, uint32_t *handles, uint64_t *points, uint32_t n, uint32_t flags);
int drmGetCap(int fd, uint64_t capability, uint64_t *value);
int drmSyncobjCreate(int fd, uint32_t flags, uint32_t *handle);
int drmSyncobjDestroy(int fd, uint32_t handle);
int drmSyncobjHandleToFD(int fd, uint32_t handle, int *obj_fd);
int drmSyncobjFDToHandle(int fd, int obj_fd, uint32_t *handle);
int drmSyncobjImportSyncFile(int fd, uint32_t handle, int sync_file_fd);
int drmSyncobjExportSyncFile(int fd, uint32_t handle, int *sync_file_fd);
int drmSyncobjWait(int fd, uint32_t *handles, unsigned n, int64_t timeout_nsec, unsigned flags, uint32_t *first_signaled);
int drmSyncobjReset(int fd, const uint32_t *handles, uint32_t n);
int drmSyncobjSignal(int fd, const uint32_t *handles, uint32_t n);
int drmSyncobjTimelineSignal(int fd, const uint32_t *handles, uint64_t *points, uint32_t n);
int drmSyncobjTimelineWait(int fd, uint32_t *handles, uint64_t *points, unsigned n, int64_t timeout_nsec, unsigned flags,
    uint32_t *first_signaled);
int drmSyncobjQuery(int fd, uint32_t *handles, uint64_t *points, uint32_t n);
int drmSyncobjTransfer(int fd, uint32_t dst, uint64_t dst_point, uint32_t src, uint64_t src_point, uint32_t flags);

#ifdef __cplusplus
}
#endif
#endif

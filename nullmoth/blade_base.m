// SPDX-License-Identifier: GPL-3.0-only
// Part of NullMoth's Metal driver as built for this project (tools/nullmoth_metal.sh), included at the end of its NVMTLDevice.m. Not for our own GPL-2.0-only files.
// NullMoth's device stands on MTLIOAccelDevice, which opens the accelerator in the kernel its own way; ours does not speak that. Here it stands on _MTLDevice, which
// asks the kernel nothing (NVK reaches the chip by itself), and this file gives what the class between them gave.
#include <objc/runtime.h>
static char kBladePort;
static void blade_keep_port(id dev, mach_port_t port) { objc_setAssociatedObject(dev, &kBladePort, @(port), OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
@implementation NVMTLDevice (BladeBase)
- (instancetype)initWithAcceleratorPort:(mach_port_t)port options:(unsigned long long)options { (void)options; return [self initWithAcceleratorPort:port]; }
- (mach_port_t)acceleratorPort { return [objc_getAssociatedObject(self, &kBladePort) unsignedIntValue]; }
- (uint64_t)registryID { uint64_t id = 0; mach_port_t p = [self acceleratorPort]; if (p) IORegistryEntryGetRegistryEntryID(p, &id); return id; }
- (BOOL)isLowPower { return NO; }
- (BOOL)isHeadless { return NO; }
- (BOOL)isRemovable { return NO; }
- (BOOL)isBuiltIn { return YES; }
- (BOOL)isSlotted { return NO; }
- (MTLDeviceLocation)location { return MTLDeviceLocationBuiltIn; }
- (NSUInteger)locationNumber { return 0; }
- (uint64_t)maxTransferRate { return 0; }
- (uint64_t)peerGroupID { return 0; }
- (uint32_t)peerIndex { return 0; }
- (uint32_t)peerCount { return 0; }
- (BOOL)supportPriorityBand { return NO; }
- (BOOL)supportLazyInitialization { return NO; }
- (BOOL)lazyInitialize { return YES; }
- (void *)deviceRef { return NULL; }
- (void *)sharedRef { return NULL; }
- (void **)hwResourcePools { return NULL; }
- (uint32_t)hwResourcePoolCount { return 0; }
- (id)akResourceListPool { return nil; }
- (id)akPrivateResourceListPool { return nil; }
- (void)_addResource:(id)r { (void)r; }
- (void)_removeResource:(id)r { (void)r; }
- (void)kickCleanupQueue {}
- (void)updateResourcePoolPurgeability {}
- (void)updateGPUSelectionProperties {}
@end
#if !NVMTL_RELEASE   // tools/nullmoth_try.sh puts this bundle in the place of ours. Installed, ours has the class of this name and makes an NVMTLDevice.
@interface XnuCpuMetalDevice : NVMTLDevice @end
@implementation XnuCpuMetalDevice
@end
#endif

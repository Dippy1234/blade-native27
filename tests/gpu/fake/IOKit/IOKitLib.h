// Just enough of macOS's IOKit for mesa/blade/bladedrm.c, answered by tests/gpu/rig.cpp.
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef uint32_t io_connect_t, io_service_t, mach_port_t, io_object_t;
typedef int kern_return_t;
typedef uint64_t mach_vm_address_t, mach_vm_size_t;
enum { IO_OBJECT_NULL = 0, KERN_SUCCESS = 0, kIOMainPortDefault = 0, kIOMapAnywhere = 1, kIOMapOverwrite = 0x10000000 };
#define kIOReturnUnsupported ((kern_return_t)0xe00002c7)
const char *IOServiceMatching(const char *name);
io_service_t IOServiceGetMatchingService(mach_port_t, const char *match);
kern_return_t IOServiceOpen(io_service_t, mach_port_t, uint32_t type, io_connect_t *);
kern_return_t IOServiceClose(io_connect_t);
kern_return_t IOObjectRelease(io_object_t);
mach_port_t mach_task_self(void);
kern_return_t IOConnectCallScalarMethod(io_connect_t, uint32_t selector, const uint64_t *in, uint32_t ins, uint64_t *out, uint32_t *outs);
kern_return_t IOConnectMapMemory64(io_connect_t, uint32_t type, mach_port_t, mach_vm_address_t *at, mach_vm_size_t *size, uint32_t options);
kern_return_t IOConnectUnmapMemory64(io_connect_t, uint32_t type, mach_port_t, mach_vm_address_t at);
#ifdef __cplusplus
}
#endif

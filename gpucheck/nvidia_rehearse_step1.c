// Linked into the rehearsal's copy of the driver only (tools/nvidia_core.py rehearsal): what NVRM::go(1) does after rm_init_rm, with the laptop's own
// numbers for an RTX 3050 Ti Laptop. The registers are gpucheck/nvidia_rehearse.c's pretend ones.
#include "nv.h"
#include "nv-priv.h"
#include "os-interface.h"
int blade_say(const char *, ...);
NvBool rm_init_rm(nvidia_stack_t *);
int blade_rehearse_step1(void);
static nv_state_t gpu;
int blade_rehearse_step1(void)
{
	nv_state_t *nv = &gpu;
#define STEP(what, x) do { const NvBool ok_ = (x); blade_say("REHEARSAL %s: %s\n", what, ok_ ? "ok" : "FAILED"); if (!ok_) return 1; } while (0)
	nv->pci_info.bus = 0xf3;
	nv->pci_info.vendor_id = 0x10de;
	nv->pci_info.device_id = 0x25a0;
	nv->subsystem_vendor = 0x1414;
	nv->subsystem_id = 0x0054;
	nv->regs = &nv->bars[NV_GPU_BAR_INDEX_REGS];
	nv->fb = &nv->bars[NV_GPU_BAR_INDEX_FB];
	nv->regs->cpu_address = 0xa3000000ULL;
	nv->regs->size = 0x1000000;
	nv->fb->cpu_address = 0x7e00000000ULL;
	nv->fb->size = 0x100000000ULL;
	STEP("rm_init_rm", rm_init_rm(NULL));
	STEP("event locks of the control device", rm_init_event_locks(NULL, nv_get_ctl_state()));
	STEP("event locks of the chip", rm_init_event_locks(NULL, nv));
	rm_write_registry_string(NULL, NULL, "RmMsg", ":", 1);
	rm_write_registry_dword(NULL, NULL, "ResmanDebugLevel", 0);
	rm_write_registry_dword(NULL, NULL, "RmGspTimeoutClassification", 1);
	rm_write_registry_dword(NULL, NULL, "PreserveVideoMemoryAllocations", 1);
	STEP("is it supported", rm_is_supported_device(NULL, nv) == NV_OK);
	STEP("private state", rm_init_private_state(NULL, nv));
	rm_set_rm_firmware_requested(NULL, nv);
	STEP("the end of step 1", NV_TRUE);
	return 0;
}

// As far as a pretend chip carries it: the beginning of NVRM::go(2).
int blade_rehearse_step2(void);
int blade_rehearse_step2(void)
{
	gpu.os_state = &gpu;
	gpu.interrupt_line = 1;
	STEP("rm_init_adapter", rm_init_adapter(NULL, &gpu));
	return 0;
}

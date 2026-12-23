// SPDX-License-Identifier: GPL-2.0-only
// BladeBluetooth: gives Intel's Bluetooth chip a random address before it needs one.
// macOS starts scans and advertisements that use a "random address" without setting it first, as Apple's chips allow. Intel's chip follows
// the Bluetooth standard and refuses ("invalid parameters", 0x12); bluetoothd then starts again, for ever (Razer, "LE_Scan STATUS 718").
// Every command to a USB device passes IOUSBHostDevice::deviceRequest; the collection sends that function here (tools/collection_probe.py).
// What to send when: BtdAdvAddress.hpp, from Eric-BlueToolFixup; the idea is OpenIntelWireless's IntelBTPatcher.
// Only an Intel Bluetooth controller is touched. blade-bt=0: everything goes straight on. No addresses are logged.
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <IOKit/IOService.h>
#include <libkern/OSAtomic.h>
#include <pexpert/pexpert.h>
#include "BtdAdvAddress.hpp"

struct BladeUsbRequest {                // StandardUSB::DeviceRequest
	uint8_t type, request;
	uint16_t value, index, length;
};
static_assert(sizeof(BladeUsbRequest) == 8, "USB setup packet");

extern "C" {
IOReturn blade_bt_request(void *that, IOService *provider, BladeUsbRequest *request, void *data, IOMemoryDescriptor *descriptor,
    unsigned int *length, void *completion, uint32_t timeout);
IOReturn blade_bt_request_original(void *that, IOService *provider, BladeUsbRequest *request, void *data, IOMemoryDescriptor *descriptor,
    unsigned int *length, void *completion, uint32_t timeout);
}
__asm__(".text\n.globl _blade_bt_request_original\n.p2align 4\n_blade_bt_request_original:\n.fill 32, 1, 0xcc\n");

static IOLock *volatile gLock;
static btd::adv::State gState;
static void *gOwner;
static uint32_t gResets, gExtra, gFailed, gTold;

static IOLock *
lock()
{
	if (gLock == nullptr) {
		IOLock *fresh = IOLockAlloc();
		if (fresh != nullptr && !OSCompareAndSwapPtr(nullptr, fresh, (void *volatile *)&gLock)) {
			IOLockFree(fresh);
		}
	}
	return gLock;
}

static bool
wanted()
{
	static int on = -1;
	if (on < 0) {
		int value = 1;
		on = !PE_parse_boot_argn("blade-bt", &value, sizeof(value)) || value != 0;
	}
	return on;
}

static bool
intelBluetooth(void *object)
{
	IORegistryEntry *entry = static_cast<IORegistryEntry *>(object);
	OSObject *vendor = entry->copyProperty("idVendor"), *kind = entry->copyProperty("bDeviceClass");
	OSNumber *v = OSDynamicCast(OSNumber, vendor), *k = OSDynamicCast(OSNumber, kind);
	const bool is = v != nullptr && v->unsigned32BitValue() == 0x8087 && k != nullptr && k->unsigned32BitValue() == 0xe0;
	OSSafeReleaseNULL(vendor);
	OSSafeReleaseNULL(kind);
	return is;
}

// One more command of ours, waited for. A buffer from IOMalloc is what the driver's own callers with `data` pass.
static IOReturn
send(void *that, IOService *provider, const BladeUsbRequest *like, const uint8_t *bytes, uint16_t size, uint32_t timeout)
{
	uint8_t *copy = static_cast<uint8_t *>(IOMallocData(size));
	if (copy == nullptr) {
		return kIOReturnNoMemory;
	}
	memcpy(copy, bytes, size);
	BladeUsbRequest request = *like;
	request.length = size;
	unsigned int length = size;
	const IOReturn result = blade_bt_request_original(that, provider, &request, copy, nullptr, &length, nullptr,
	    timeout == 0 || timeout > 1000 ? 1000 : timeout);
	IOFreeData(copy, size);
	OSIncrementAtomic(result == kIOReturnSuccess ? &gExtra : &gFailed);
	return result;
}

IOReturn
blade_bt_request(void *that, IOService *provider, BladeUsbRequest *request, void *data, IOMemoryDescriptor *descriptor,
    unsigned int *length, void *completion, uint32_t timeout)
{
	uint8_t command[3 + UINT8_MAX] = {};
	size_t size = 0;

	// HCI commands: class request 0 to the device (0x20) or, from some callers, its interface (0x21)
	if (that != nullptr && provider != nullptr && request != nullptr && (request->type == 0x20 || request->type == 0x21) &&
	    request->request == 0 && request->length >= 3 && wanted() && intelBluetooth(that) && lock() != nullptr) {
		if (data != nullptr) {
			size = min((size_t)request->length, sizeof(command));
			memcpy(command, data, size);
		} else if (descriptor != nullptr && descriptor->prepare(kIODirectionOut) == kIOReturnSuccess) {
			size = descriptor->readBytes(0, command, min(min((size_t)request->length, (size_t)descriptor->getLength()), sizeof(command)));
			descriptor->complete(kIODirectionOut);
		}
	}
	if (size < 3) {
		return blade_bt_request_original(that, provider, request, data, descriptor, length, completion, timeout);
	}

	const uint16_t opcode = (uint16_t)(command[0] | command[1] << 8);
	IOLockLock(gLock);
	if (gOwner != that) {
		gState = btd::adv::State{};
		gOwner = that;
	}
	const btd::adv::Action action = btd::adv::observe(gState, command, size);
	IOLockUnlock(gLock);

	if (opcode == btd::adv::kReset) {
		const uint32_t n = (uint32_t)OSIncrementAtomic(&gResets) + 1;
		if (n <= 8 || n % 32 == 0) {
			IOLog("blade-bt: the chip is reset, number %u; %u addresses added, %u refused\n", n, gExtra, gFailed);
		}
	}
	if (action.sendLegacyScanAddress) {
		static const uint8_t address[9] = {0x05, 0x20, 0x06, 0x94, 0x50, 0x64, 0xd0, 0x78, 0x6b};      // IntelBTPatcher's fixed one
		send(that, provider, request, address, sizeof(address), timeout);
	}
	for (unsigned i = 0; i < action.beforeCount; i++) {
		if (send(that, provider, request, action.before[i], sizeof(action.before[i]), timeout) != kIOReturnSuccess) {
			IOLockLock(gLock);
			if (gOwner == that) {
				gState.needReassert |= 1U << action.beforeHandle[i];
			}
			IOLockUnlock(gLock);
		}
	}
	const IOReturn result = blade_bt_request_original(that, provider, request, data, descriptor, length, completion, timeout);
	if (result != kIOReturnSuccess && OSIncrementAtomic(&gTold) < 20) {
		IOLog("blade-bt: command %04x answered %08x\n", opcode, result);
	}
	return result;
}

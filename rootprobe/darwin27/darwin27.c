/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * macOS 27's programs on the 25G342 Intel Sandbox kext, from the owner's xnulinux x86/kexts/XnuDarwin27.
 * Linked into the kernel here, not a kext. collection_probe.py redirects two Sandbox functions to these wrappers:
 *  - profile_init: 27 numbers its operations differently (204 against 200), so each profile is renumbered
 *  - hook_policy_syscall: 27 adds call 0x108, which verifies a directory's storage class
 * Profiles are still enforced. One that cannot be translated goes on unchanged and the kext refuses it.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/vnode.h>
#include <libkern/OSAtomic.h>
#include <libkern/libkern.h>
#include <pexpert/pexpert.h>
#include <string.h>

#include "sandbox_profile.h"
#include "sandbox_storage_class.h"
#include "sandbox_table.h"

struct proc;
extern int vnode_getfromfd(vfs_context_t ctx, int fd, vnode_t *vpp);
extern int mac_vnop_getxattr(vnode_t vp, const char *name, char *buf, size_t len, size_t *attrlen);

/* Room for the displaced instructions and the jump back: kcgen fills it, and refuses anything but this pattern. */
#define ORIGINAL(name) __asm__(".text\n.globl _" #name "\n.p2align 4\n_" #name ":\n.fill 32, 1, 0xcc\n")
ORIGINAL(x27_profile_init_original);
ORIGINAL(x27_policy_syscall_original);
extern int x27_profile_init_original(void *profile, unsigned char *data, size_t size);
extern int x27_policy_syscall_original(struct proc *p, int call, user_addr_t arg);

int x27_profile_init(void *profile, unsigned char *data, size_t size);
int x27_policy_syscall(struct proc *p, int call, user_addr_t arg);

static volatile UInt32 x27_logged;      /* the messages already given: one of each is enough */

static int
x27_first(UInt32 bit)
{
	return !(OSBitOrAtomic(bit, &x27_logged) & bit);
}

extern void *IOMallocData(vm_size_t size);
extern void IOFreeData(void *address, vm_size_t size);

/* The kext's own data allocations (smalloc_data): 16 bytes before the data, the tag 'sbox' and the whole size. */
#define X27_SBOX_TAG 0x73626f78u

/*
 * Apple's 26 Recovery (25G83) numbers 198 operations; the 25G342 kext wants 200. The kext owns the buffer from
 * profile_init on and frees it by its header, so a grown profile goes in a new buffer of the same kind and the old
 * one is freed here. Returns -1 when this is not such a profile (the caller goes on as before).
 */
static int
x27_profile_init_recovery(void *profile, unsigned char *data, size_t size)
{
	size_t length;
	unsigned reason;
	int status = sandbox_profile_grow_plan(data, size, &sandbox_layout_recovery, &length, &reason);

	if (status == SANDBOX_PASS) {
		return -1;
	}
	if (status == SANDBOX_REFUSED) {
		if (x27_first(1u << 30)) {
			printf("Blade Native 27: a Recovery Sandbox profile could not be translated (reason %#x)\n", reason);
		}
		return -1;
	}
	if (x27_first(1u << 29)) {
		printf("Blade Native 27: Recovery Sandbox profiles go from %u to %u operations\n",
		    sandbox_layout_recovery.target_ops, sandbox_layout_recovery.donor_ops);
	}
	if (length == size) {
		sandbox_profile_grow(data, size, &sandbox_layout_recovery, data);
		return x27_profile_init_original(profile, data, size);
	}
	uint32_t *header = (uint32_t *)(void *)(data - 16);
	if (header[0] != X27_SBOX_TAG || header[1] < size + 16 || length > 0xffffff00u) {
		printf("Blade Native 27: a Recovery Sandbox profile is not in a kext buffer\n");
		return -1;
	}
	uint32_t *grown = IOMallocData(length + 16);
	if (!grown) {
		return ENOMEM;
	}
	grown[0] = X27_SBOX_TAG;
	grown[1] = (uint32_t)(length + 16);
	grown[2] = grown[3] = 0;
	sandbox_profile_grow(data, size, &sandbox_layout_recovery, (unsigned char *)(grown + 4));
	int error = x27_profile_init_original(profile, (unsigned char *)(grown + 4), length);
	/* The profile owns the new buffer now (freed with it, also on error): the old one is no one's. */
	uint32_t whole = header[1];
	header[0] = 0;
	IOFreeData(header, whole);
	return error;
}

int
x27_profile_init(void *profile, unsigned char *data, size_t size)
{
	size_t length;
	unsigned reason;
	int recovery = x27_profile_init_recovery(profile, data, size);

	if (recovery >= 0) {
		return recovery;
	}
	int status = sandbox_profile_adapt(data, size, &sandbox_layout, &length, &reason);

	if (status == SANDBOX_ADAPTED && x27_first(1u << 31)) {
		printf("Blade Native 27: Sandbox profiles go from %u to %u operations\n", sandbox_layout.target_ops,
		    sandbox_layout.donor_ops);
	} else if (status == SANDBOX_REFUSED && x27_first(reason)) {
		printf("Blade Native 27: a Sandbox profile could not be translated (reason %#x)\n", reason);
	}
	return x27_profile_init_original(profile, data, length);
}

static int
x27_verify_storage_class(user_addr_t arg)
{
	uint64_t request[2];
	char requested[SANDBOX_CLASS_MAX], value[SANDBOX_CLASS_MAX] = { 0 };
	size_t length = 0;
	vnode_t vp;
	int fd, error;

	if ((error = copyin(arg, request, sizeof(request)))) {
		return error;
	}
	if (!request[1]) {
		return EINVAL;
	}
	if ((error = copyinstr(request[1], requested, sizeof(requested), &length)) ||
	    (error = sandbox_storage_class_fd(request[0], &fd)) ||
	    (error = vnode_getfromfd(vfs_context_current(), fd, &vp))) {
		return error;
	}
	length = 0;
	error = mac_vnop_getxattr(vp, "com.apple.rootless", value, sizeof(value), &length);
	vnode_put(vp);
	if (error) {
		return error;
	}
	if (length >= sizeof(value)) {
		return ERANGE;
	}
	value[length] = 0;
	return sandbox_storage_class_verdict(value, length, requested);
}

int
x27_policy_syscall(struct proc *p, int call, user_addr_t arg)
{
	return call == SANDBOX_VERIFY_STORAGE_CLASS ? x27_verify_storage_class(arg) :
	       x27_policy_syscall_original(p, call, arg);
}

#include "disk_images.inc"
#include "model.inc"

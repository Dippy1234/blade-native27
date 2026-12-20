/*
 * The owner's account, made once, just before opendirectoryd, which keeps the accounts, starts. tools/set_account.py
 * puts it on the Micron and the loader leaves it behind the memory map. An account that exists is never changed.
 * The last item is the account's own record, so an interrupted start tries again.
 */
#include <libkern/crc.h>
#include <pexpert/pexpert.h>
#include <i386/machine_routines.h>
#include "../blade_account.h"

extern int unlink1(vfs_context_t, vnode_t, user_addr_t, enum uio_seg, int);

static void
blade_write_account(void)
{
	static uint8_t file[BLADE_ACCOUNT_BYTES];
	static const char *const index[] = {"sqlindex", "sqlindex-wal", "sqlindex-shm"};
	const BladeAccount *head = (const BladeAccount *)(const void *)file;
	const boot_args *args = (const boot_args *)PE_state.bootArgs;
	const addr64_t from = (addr64_t)args->MemoryMap + 256 * 1024 - sizeof(file);
	vfs_context_t ctx = vfs_context_kernel();
	const BladeAccountItem *item = NULL;
	const char *path = NULL;
	const uint8_t *data;
	uint32_t offset = sizeof(*head), end, i;
	vnode_t record = NULLVP;
	int error = 0;

	if (args->MemoryMapSize > 256 * 1024 - sizeof(file)) {
		return;
	}
	for (i = 0; i < sizeof(file); i++) {
		file[i] = (uint8_t)ml_phys_read_byte_64(from + i);
		ml_phys_write_byte_64(from + i, 0);
	}
	if (memcmp(head->magic, "BLADEAC1", 8) != 0) {
		return;
	}
	end = head->length <= sizeof(file) - sizeof(*head) ? (uint32_t)sizeof(*head) + head->length : 0;
	if (!end || head->count == 0 || crc32(0, file + sizeof(*head), head->length) != head->crc) {
		printf("Blade Native 27: the account file is damaged\n");
		goto done;
	}
	for (i = 0; i < head->count; i++) {
		if ((item = blade_account_next(file, end, &offset, &path, &data)) == NULL) {
			break;
		}
	}
	if (item == NULL || offset != end || item->folder) {
		printf("Blade Native 27: the account file is not valid\n");
		goto done;
	}
	if (vnode_lookup(path, 0, &record, ctx) == 0) {
		vnode_put(record);
		printf("Blade Native 27: the account exists already\n");
		goto done;
	}
	/* opendirectoryd makes its index again from the records. An old one might not know the new account. */
	for (i = 0; i < sizeof(index) / sizeof(index[0]); i++) {
		char old[96];
		snprintf(old, sizeof(old), "/System/Volumes/Data/private/var/db/dslocal/nodes/Default/%s", index[i]);
		(void)unlink1(ctx, NULLVP, CAST_USER_ADDR_T(old), UIO_SYSSPACE, 0);
	}
	for (i = 0, offset = sizeof(*head); i < head->count && error == 0; i++) {
		item = blade_account_next(file, end, &offset, &path, &data);
		error = blade_account_item(path, data, (int)item->size, item->uid, item->gid, item->mode, item->folder != 0, ctx);
	}
	/* Never the name: the owner photographs this screen. */
	printf("Blade Native 27: account %s (item %u of %u, error %d)\n", error ? "NOT made" : "made", i, head->count, error);
done:
	memset(file, 0, sizeof(file));
}

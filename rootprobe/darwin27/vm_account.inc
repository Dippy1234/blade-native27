/*
 * Boot-arg blade-account=1 (VM-only kernels): write the test account of tools/vm_account.py to the Data volume just
 * before opendirectoryd, which keeps the accounts, starts. blade-account=2 also makes loginwindow log it in by itself.
 */
#include "vm_account.h"

static void
blade_write_account(void)
{
	vfs_context_t ctx = vfs_context_kernel();
	int wanted = 0;

	if (!PE_parse_boot_argn("blade-account", &wanted, sizeof(wanted)) || !wanted) {
		return;
	}
	for (size_t i = 0; i < sizeof(blade_account) / sizeof(blade_account[0]); i++) {
		if (blade_account[i].login && wanted != 2) {
			continue;
		}
		int error = blade_account_item(blade_account[i].path, blade_account[i].data, blade_account[i].size,
		    blade_account[i].uid, blade_account[i].gid, blade_account[i].mode, blade_account[i].folder, ctx);
		blade_say("blade-account %s (%d)\n", blade_account[i].path, error);
	}
}

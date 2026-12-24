/*
 * macOS 27.3.1's FSKit on the 25G342 Intel lifs kext, the way every disk with a file system in user space is mounted (NTFS always;
 * FAT and exFAT unless the kernel's own drivers are chosen).
 *
 * lifs asks fskitd with Mach messages 0x29a to 0x2c1. Both ends were compared one by one (2026-12-24): the numbers are the same, but
 * 27.3.1 wants 26 of them 32 bytes longer, with the audit token of the program that asks as the last field, and "reclaim" 4 bytes
 * longer, with the number of lookups given back. fskitd refuses a message of another size without an answer, and lifs waits for the
 * answer without a time limit: that was the disk that never came up. collection_probe.py sends lifs' messages, and only those,
 * through here (the automounter's have the same numbers), and lets three longer answers in (lifs_answers).
 */
#define BLADE_LIFS_FIRST 0x29au
#define BLADE_LIFS_LONGEST 0x980u
/* FSItem tryReclaimWithBlock: more than it counted means "all", then the item goes, as it did in 26. -1 would mean "not known". */
#define BLADE_LIFS_ALL_LOOKUPS 0x7fffffffu

/* bit n: message 0x29a + n ends with an audit token in 27.3.1 */
#define BLADE_LIFS_TOKEN ( \
	1ull << 0x00 | 1ull << 0x05 | 1ull << 0x07 | 1ull << 0x08 | 1ull << 0x09 | 1ull << 0x0a | 1ull << 0x0b | 1ull << 0x0c | \
	1ull << 0x0d | 1ull << 0x0e | 1ull << 0x0f | 1ull << 0x10 | 1ull << 0x11 | 1ull << 0x12 | 1ull << 0x13 | 1ull << 0x14 | \
	1ull << 0x15 | 1ull << 0x16 | 1ull << 0x17 | 1ull << 0x18 | 1ull << 0x1f | 1ull << 0x20 | 1ull << 0x21 | 1ull << 0x22 | \
	1ull << 0x23 | 1ull << 0x24)
#define BLADE_LIFS_RECLAIM 0x1eu

static uint32_t
blade_lifs_extra(uint32_t id)
{
	uint32_t n = id - BLADE_LIFS_FIRST;

	return n < 64 && (BLADE_LIFS_TOKEN >> n & 1) ? 32 : n == BLADE_LIFS_RECLAIM ? 4 : 0;
}

mach_msg_return_t blade_lifs_send(mach_msg_header_t *message, mach_msg_size_t size);
mach_msg_return_t
blade_lifs_send(mach_msg_header_t *message, mach_msg_size_t size)
{
	uint32_t extra = blade_lifs_extra((uint32_t)message->msgh_id), count = BLADE_LIFS_ALL_LOOKUPS;
	uint64_t few[0x200 / 8];                /* most are short, and reclaim comes when memory is scarce */
	mach_msg_return_t result;
	audit_token_t token;
	uint8_t *copy;

	if (!extra || size < sizeof(*message) || size > BLADE_LIFS_LONGEST) {
		return mach_msg_send_from_kernel_proper(message, size);
	}
	copy = size + extra <= sizeof(few) ? (uint8_t *)few : kalloc_data(size + extra, Z_WAITOK);
	if (!copy) {
		return MACH_SEND_NO_BUFFER;
	}
	memcpy(copy, message, size);
	if (extra == sizeof(token)) {
		task_get_audit_token(current_task(), &token);
		memcpy(copy + size, &token, sizeof(token));
	} else {
		memcpy(copy + size, &count, sizeof(count));
	}
	result = mach_msg_send_from_kernel_proper((mach_msg_header_t *)(void *)copy, size + extra);
	if (copy != (uint8_t *)few) {
		kfree_data(copy, size + extra);
	}
	return result;
}

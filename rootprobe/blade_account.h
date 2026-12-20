// The owner's macOS account as tools/set_account.py writes it: a fixed-size file, "BLADEAC1", then the length and the
// CRC-32 of the items, the number of items, and the items. Shared by the loader, the kernel and the tests.
#pragma once
#include <stdint.h>
#define BLADE_ACCOUNT_BYTES 16384

typedef struct __attribute__((packed)) {
	uint8_t magic[8];
	uint32_t length, crc, count;
} BladeAccount;

typedef struct __attribute__((packed)) {
	uint16_t path, mode;            // the path's length with its final 0
	uint32_t uid, gid, size, folder;
} BladeAccountItem;                     // then the path, then the data

// The item at *offset, with its path and data; moves *offset on. Null when it is not well formed.
static inline const BladeAccountItem *
blade_account_next(const uint8_t *file, uint32_t end, uint32_t *offset, const char **path, const uint8_t **data)
{
	static const char root[] = "/System/Volumes/Data/";
	if (end > BLADE_ACCOUNT_BYTES || *offset > end || end - *offset < sizeof(BladeAccountItem)) {
		return 0;
	}
	const BladeAccountItem *item = (const BladeAccountItem *)(const void *)(file + *offset);
	uint32_t left = end - *offset - (uint32_t)sizeof(*item);
	if (item->path < sizeof(root) || item->path > 256 || item->path > left || item->size > left - item->path ||
	    item->folder > 1 || (item->folder && item->size) || item->mode > 0777) {
		return 0;
	}
	*path = (const char *)(item + 1);
	*data = (const uint8_t *)*path + item->path;
	for (uint32_t i = 0; i < item->path; i++) {
		char c = (*path)[i];
		if ((i < sizeof(root) - 1 && c != root[i]) || (c == 0) != (i == item->path - 1u) ||
		    (c == '.' && (*path)[i + 1] == '.')) {
			return 0;
		}
	}
	*offset += (uint32_t)sizeof(*item) + item->path + item->size;
	return item;
}

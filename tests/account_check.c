// Reads an account file with the kernel's own parser and lists it.
#include "../rootprobe/blade_account.h"
#include <stdio.h>
int main(int argc, char **argv)
{
	static uint8_t file[BLADE_ACCOUNT_BYTES + 1];
	FILE *f = argc == 2 ? fopen(argv[1], "rb") : 0;
	if (!f || fread(file, 1, sizeof(file), f) != BLADE_ACCOUNT_BYTES) return 2;
	const BladeAccount *head = (const BladeAccount *)(const void *)file;
	uint32_t offset = sizeof(*head), end = offset + head->length;
	const char *path; const uint8_t *data;
	for (uint32_t i = 0; i < head->count; i++) {
		const BladeAccountItem *item = blade_account_next(file, end, &offset, &path, &data);
		if (!item) { printf("bad item %u\n", i); return 1; }
		printf("%s %u %u %o %u %u\n", path, item->uid, item->gid, item->mode, item->size, item->folder);
	}
	return offset == end ? 0 : 3;
}

/*
 * The Mac's model as programs see it (hw.model, hw.product). AppleACPIPlatform makes it from the firmware ("MSFT0,2" on the Surface).
 * With the boot-arg blade-model=NAME (the owner's choice, 2026-12-22) programs get NAME instead; without it nothing changes.
 * Only the name: the serial number, the UUID and the kind of processor stay what they are. probe.inc sets the registry's copy.
 */
ORIGINAL(x27_model_original);
extern int x27_model_original(void *platform, char *name, int size);
int x27_model(void *platform, char *name, int size);

/* "Mac17,11": letters, then digits, a comma and digits */
bool blade_model_name(char *to, uint32_t size);
bool
blade_model_name(char *to, uint32_t size)
{
	uint32_t i = 0, start;

	if (size < 32 || !PE_parse_boot_argn("blade-model", to, 32)) {
		return false;
	}
	to[31] = 0;
	while ((to[i] >= 'A' && to[i] <= 'Z') || (to[i] >= 'a' && to[i] <= 'z')) {
		i++;
	}
	for (int part = 0; i && part < 2; part++) {
		for (start = i; to[i] >= '0' && to[i] <= '9'; i++) {
		}
		if (i == start || to[i] != (part ? 0 : ',')) {
			return false;
		}
		i += !part;
	}
	return i != 0;
}

int
x27_model(void *platform, char *name, int size)
{
	char wanted[32] = "";

	if (name && size > 0 && blade_model_name(wanted, sizeof(wanted))) {
		strlcpy(name, wanted, (size_t)size);
		return 1;
	}
	return x27_model_original(platform, name, size);
}

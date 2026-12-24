// Which programs draw with the NVIDIA chip: those the owner lists, by the name of their application, helpers inside it included. Everything else, and
// everything while the chip is not running, draws with the Intel chip.
//   defaults write -g BladeNvidiaApps -array "Geekbench 7" "Blender"
#pragma once
#include <string.h>
// "/Applications/Geekbench 7.app/Contents/Resources/helper" is of "Geekbench 7"; a program outside an application goes by its own name.
static bool blade_of_application(const char *path, const char *name)
{
	const size_t n = name ? strlen(name) : 0;
	if (!path || !n || strchr(name, '/')) return false;
	for (const char *p = path; (p = strchr(p, '/')); ) {
		p++;
		if (!strncmp(p, name, n) && (!strncmp(p + n, ".app/", 5) || !p[n])) return true;
	}
	return false;
}

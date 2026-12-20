// The drivers' messages go to the boot log on the Micron: the kernel passes its blade_say() in the service's "BladeSay".
#pragma once
extern void (*bladeSay)(const char *, ...) __attribute__((format(printf, 1, 2)));
#define IOLog(...) do { if (bladeSay) bladeSay(__VA_ARGS__); } while (0)

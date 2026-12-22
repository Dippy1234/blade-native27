/* The decoder's own copy of Mesa asks for its settings here: the video switch is on for that copy only, and the program's settings stay
 * untouched (Safari has many threads; changing them there is not safe). All else is macOS's system library. No other library uses this file. */
#include <dlfcn.h>
#include <string.h>
__attribute__((visibility("default"))) char *getenv(const char *name)
{
	static char *(*real)(const char *);
	if (!strcmp(name, "ANV_DEBUG")) return (char *)"video-decode";
	if (!real) { void *k = dlopen("/usr/lib/libSystem.B.dylib", RTLD_LAZY); real = k ? (char *(*)(const char *))dlsym(k, "getenv") : NULL; }
	return real ? real(name) : NULL;
}

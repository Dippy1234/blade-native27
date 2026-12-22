/* For tests: puts a program under the sandbox rules of Safari's graphics program (com.apple.WebKit.GPU), read from macOS itself. Added are only what
 * our kernel allows Safari as well (running the driver, opening BladeGPU) and this project's build folder. Without the filter on method numbers, which only
 * Apple's programs may set. DYLD_INSERT_LIBRARIES=build/safari_box.dylib BLADE_BUILD=/full/path/of/build */
#include <limits.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int sandbox_init_with_parameters(const char *, unsigned long long, const char *const *, char **);
__attribute__((constructor)) static void box(void)
{
	static char rules[1 << 20], build[PATH_MAX], preferences[PATH_MAX], real[PATH_MAX];
	const char *home = getenv("HOME"), *b = getenv("BLADE_BUILD");
	FILE *f = fopen("/System/Library/Frameworks/WebKit.framework/Versions/A/Resources/com.apple.WebKit.GPUProcess.sb", "r");
	if (!home || !b || !f || !realpath(b, real)) { fputs("safari_box: FAIL: not set up\n", stderr); _exit(9); }
	size_t n = fread(rules, 1, sizeof(rules) - 4096, f);
	fclose(f);
	snprintf(build, sizeof(build), "%s", real);
	snprintf(rules + n, sizeof(rules) - n, "\n(allow file-read* file-map-executable (subpath \"/Library/GPUBundles\") (subpath \"%s\"))\n(allow iokit-open-service (iokit-registry-entry-class \"BladeGPU\"))\n", build);
	snprintf(preferences, sizeof(preferences), "%s/Library/Preferences", home);
	const char *p[] = {"ENABLE_SANDBOX_MESSAGE_FILTER", "NO", "CPU", "x86_64", "WK_FRAMEWORKS_ARE_RELOCATED", "NO", "WEBKIT2_FRAMEWORK_DIR", "/System/Library/Frameworks", "HOME_DIR", home,
		"HOME_LIBRARY_PREFERENCES_DIR", preferences, "DARWIN_USER_CACHE_DIR", "/private/var/empty", "DARWIN_USER_TEMP_DIR", "/private/var/empty", NULL};
	char *e = NULL;
	if (sandbox_init_with_parameters(rules, 0, p, &e)) { fprintf(stderr, "safari_box: FAIL: %s\n", e ? e : "?"); _exit(9); }
	fputs("safari_box: under Safari's rules\n", stderr);
}

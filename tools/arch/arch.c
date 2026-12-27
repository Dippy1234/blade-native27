// arch for /usr/local/bin: macOS's own one, on an Intel kernel, refuses "arch -arm64 PROGRAM", which install scripts and developer tools use. This one runs it:
// blade-arch: this name marks the file as ours for the installer.
// a program with an ARM half through the translator, a script and macOS's own tools (they have an Intel half, which is quicker) as they are. Everything else is handed to /usr/bin/arch unchanged.
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#define REAL "/usr/bin/arch"
#define HAO "/usr/libexec/hao"
extern char **environ;
__attribute__((used)) static const char mark[] = "blade-arch";
static int is_arm(const char *a) { return !strcmp(a, "arm64") || !strcmp(a, "arm64e"); }
static int is_system(const char *p)
{
    static const char *const own[] = {"/System/", "/usr/", "/bin/", "/sbin/", "/Library/Apple/"};
    if (!strncmp(p, "/usr/local/", 11) || !strncmp(p, "/System/Volumes/Data/", 21)) return 0;
    for (size_t i = 0; i < sizeof own / sizeof *own; i++) if (!strncmp(p, own[i], strlen(own[i]))) return 1;
    return 0;
}
enum { INTEL = 1, ARM = 2 };
static int halves(const char *p)        /* 0: no program file (a script) */
{
    uint32_t b[1024] = {0};
    int fd = open(p, O_RDONLY | O_CLOEXEC), h = 0;
    if (fd < 0) return 0;
    ssize_t n = read(fd, b, sizeof b);
    close(fd);
    if (n < 8) return 0;
    if (b[0] == MH_MAGIC_64) return b[1] == CPU_TYPE_ARM64 ? ARM : INTEL;
    int wide = b[0] == FAT_CIGAM_64;
    if (b[0] != FAT_CIGAM && !wide) return 0;
    uint32_t count = OSSwapBigToHostInt32(b[1]), step = wide ? 8 : 5;
    for (uint32_t i = 0; i < count && (2 + (i + 1) * step) * 4 <= (uint32_t)n; i++) h |= OSSwapBigToHostInt32(b[2 + i * step]) == CPU_TYPE_ARM64 ? ARM : INTEL;
    return h;
}
static int find(const char *name, char out[PATH_MAX])
{
    struct stat st;
    if (strchr(name, '/')) return snprintf(out, PATH_MAX, "%s", name) < PATH_MAX && !stat(out, &st);
    const char *path = getenv("PATH");
    char *all = strdup(path ? path : "/usr/bin:/bin:/usr/sbin:/sbin"), *rest = all, *d;
    while (all && (d = strsep(&rest, ":")))
        if (snprintf(out, PATH_MAX, "%s/%s", *d ? d : ".", name) < PATH_MAX && !stat(out, &st) && S_ISREG(st.st_mode) && !access(out, X_OK)) return 1;
    return 0;
}
int main(int argc, char **argv)
{
    char path[PATH_MAX], full[PATH_MAX];
    int i = 1, arm = 0, other = 0;
    /* first only looked at: nothing is changed before it is sure that the call is ours */
    for (; i < argc && argv[i][0] == '-'; i++) {
        const char *o = argv[i];
        if (!strcmp(o, "-arch") && i + 1 < argc) { if (is_arm(argv[++i])) arm = arm ? arm : 1 + other; else other = 1; }
        else if (is_arm(o + 1) || (o[1] == '-' && is_arm(o + 2))) arm = arm ? arm : 1 + other;
        else if ((!strcmp(o, "-e") || !strcmp(o, "-d")) && i + 1 < argc) i++;
        else if (!strcmp(o, "-c")) ;
        else other = 1;
    }
    if (arm != 1 || i >= argc) goto theirs;                    /* no wish for ARM, or another one before it */
    if (!find(argv[i], path)) { fprintf(stderr, "arch: posix_spawnp: %s: %s\n", argv[i], strerror(ENOENT)); return 1; }
    if (!realpath(path, full)) snprintf(full, sizeof full, "%s", path);
    int h = halves(full), through = (h & ARM) && (h & INTEL) && !is_system(full) && !access(HAO, X_OK);
    if (h == INTEL && !is_system(full)) { fprintf(stderr, "arch: posix_spawnp: %s: Bad CPU type in executable\n", argv[i]); return 1; }
    for (int k = 1; k < i; k++) {
        if (!strcmp(argv[k], "-arch")) k++;
        else if (!strcmp(argv[k], "-c")) { static char *none[] = {NULL}; environ = none; }
        else if (!strcmp(argv[k], "-d")) unsetenv(argv[++k]);
        else if (!strcmp(argv[k], "-e")) { char *s = strdup(argv[++k]); if (s && strchr(s, '=')) putenv(s); }
    }
    if (through) { char **a = calloc((size_t)(argc - i) + 2, sizeof *a); if (!a) return 1; a[0] = HAO; a[1] = path; for (int k = i + 1; k < argc; k++) a[k - i + 1] = argv[k]; execv(HAO, a); }
    else { execv(path, argv + i); if (errno == ENOEXEC) { char **a = calloc((size_t)(argc - i) + 2, sizeof *a); if (!a) return 1; a[0] = "/bin/sh"; a[1] = path; for (int k = i + 1; k < argc; k++) a[k - i + 1] = argv[k]; execv("/bin/sh", a); } }
    fprintf(stderr, "arch: posix_spawnp: %s: %s\n", argv[i], strerror(errno));
    return 1;
theirs:
    if (arm > 1) {                                             /* "-x86_64 -arm64": Intel is wished for first and is there; the real one does not know the second */
        int to = 1;
        for (int k = 1; k < argc; k++) {
            if (k < i && !strcmp(argv[k], "-arch") && k + 1 < i && is_arm(argv[k + 1])) { k++; continue; }
            if (k < i && (is_arm(argv[k] + 1) || (argv[k][1] == '-' && is_arm(argv[k] + 2)))) continue;
            argv[to++] = argv[k];
        }
        argv[to] = NULL;
    }
    argv[0] = "arch";
    execv(REAL, argv);
    perror("arch: " REAL);
    return 1;
}

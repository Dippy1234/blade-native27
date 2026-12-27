/* dotnet_ahead CROSSGEN2 OUT APP...: compiles the .NET files of apps that bring .NET 10 along to ready ARM code, once, with Microsoft's crossgen2.
 * OUT/Applications/X.app/... gets the copies, each with the time of its original (hao gives a program the copy only while the times agree). The apps are only read.
 * As root the compiler itself runs as "nobody" in a folder of its own. Copies whose original is gone or newer are removed. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fts.h>
#include <limits.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
enum { NONE, IL, READY };
static uint32_t u32(const uint8_t *b, size_t n, size_t o) { uint32_t v = 0; if (o + 4 <= n) memcpy(&v, b + o, 4); return v; }
static uint16_t u16(const uint8_t *b, size_t n, size_t o) { uint16_t v = 0; if (o + 2 <= n) memcpy(&v, b + o, 2); return v; }
static int kind(const char *path)
{
    int fd = open(path, O_RDONLY | O_NOFOLLOW), k = NONE; struct stat s;
    if (fd < 0) return NONE;
    if (fstat(fd, &s) || !S_ISREG(s.st_mode) || s.st_size < 512 || s.st_size > INT_MAX) { close(fd); return NONE; }
    size_t n = (size_t)s.st_size; uint8_t *b = mmap(0, n, PROT_READ, MAP_PRIVATE, fd, 0); close(fd);
    if (b == MAP_FAILED) return NONE;
    size_t e = u32(b, n, 0x3c), o = e + 24;
    if (u16(b, n, 0) == 0x5A4D && u32(b, n, e) == 0x4550) {
        uint32_t r = u32(b, n, o + (u16(b, n, o) == 0x20b ? 112 : 96) + 14 * 8), sec = u16(b, n, e + 6);
        for (size_t i = 0, h = o + u16(b, n, e + 20); r && i < sec; i++, h += 40) {
            uint32_t vs = u32(b, n, h + 8), va = u32(b, n, h + 12), rs = u32(b, n, h + 16), ro = u32(b, n, h + 20);
            if (r >= va && r - va < (vs > rs ? vs : rs)) { k = u32(b, n, (size_t)r - va + ro + 68) ? READY : IL; break; }
        }
    }
    munmap(b, n); return k;
}
static int ends(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); return a >= b && !strcasecmp(s + a - b, e); }
typedef struct { char *path; int kind, fw, base; off_t size; struct timespec t; } file;
static file *f; static size_t nf, cap;
static int bysize(const void *a, const void *b) { off_t x = ((const file *)a)->size, y = ((const file *)b)->size; return (x < y) - (x > y); }
static void collect(char *app)
{
    char *v[] = {app, 0}; FTS *t = fts_open(v, FTS_PHYSICAL | FTS_NOCHDIR, 0); FTSENT *e;
    nf = 0;
    while (t && (e = fts_read(t))) {
        if (e->fts_info != FTS_F || strchr(e->fts_path, '\n') || strchr(e->fts_path, '"') || !(ends(e->fts_name, ".dll") || ends(e->fts_name, ".rhp") || ends(e->fts_name, ".gha"))) continue;
        int k = kind(e->fts_path);
        if (!k) continue;
        if (nf == cap) f = realloc(f, (cap = cap * 2 + 256) * sizeof *f);
        f[nf++] = (file){strdup(e->fts_path), k, strstr(e->fts_path, "/Microsoft.NETCore.App/10.") != 0, 0, e->fts_statp->st_size, e->fts_statp->st_mtimespec};
    }
    if (t) fts_close(t);
}
static int mkdirs(char *p) { for (char *q = p + 1; (q = strchr(q, '/')); q++) { *q = 0; int r = mkdir(p, 0755); *q = '/'; if (r && errno != EEXIST) return -1; } return 0; }
static int compile(const char *cg, const char *out, const file *x)          /* in a child: 0 done, 1 not possible */
{
    char box[64] = "/private/tmp/blade-dotnet.XXXXXX", in[PATH_MAX], rsp[PATH_MAX], made[PATH_MAX], to[PATH_MAX], tmp[PATH_MAX + 8]; uid_t root = !geteuid();
    if (!mkdtemp(box)) return 1;
    if (root && chown(box, (uid_t)-2, (gid_t)-2)) return 1;
    const char *name = strrchr(x->path, '/') + 1; int stem = (int)(strlen(name) - 4), ok = 0;
    snprintf(in, sizeof in, "%s/%.*s.dll", box, stem, name); snprintf(rsp, sizeof rsp, "%s/x.rsp", box); snprintf(made, sizeof made, "%s/made.dll", box);
    if (symlink(x->path, in)) return 1;                                     /* crossgen2 takes no other ending than .dll; the name is not in the file */
    FILE *o = fopen(rsp, "w"); if (!o) return 1;
    fprintf(o, "%s\n-o:%s\n--targetos:osx\n--targetarch:arm64\n-O\n", in, made);
    size_t dir = (size_t)(name - x->path);
    for (int turn = 0; turn < 4; turn++) for (size_t i = 0; i < nf; i++) {  /* .NET's own first, then the file's neighbours, then the rest: the first of a name counts */
        const char *n = strrchr(f[i].path, '/') + 1; size_t d = (size_t)(n - f[i].path);
        int near = d == dir && !strncmp(f[i].path, x->path, d), mine = f[i].fw ? 0 : near ? 1 : f[i].base ? 2 : 3, dup = 0;
        if (mine != turn || !ends(n, ".dll")) continue;
        for (size_t j = 0; j < nf && !dup; j++) {
            const char *m = strrchr(f[j].path, '/') + 1; size_t e = (size_t)(m - f[j].path);
            int his = f[j].fw ? 0 : e == dir && !strncmp(f[j].path, x->path, e) ? 1 : f[j].base ? 2 : 3;
            dup = j != i && !strcasecmp(m, n) && ends(m, ".dll") && (his < turn || (his == turn && j < i));
        }
        if (!dup) fprintf(o, "-r:%s\n", f[i].path);
    }
    fclose(o); chmod(rsp, 0644);
    pid_t p = fork();
    if (!p) {
        int z = open("/dev/null", O_RDWR); dup2(z, 0); dup2(z, 1); dup2(z, 2);
        if (root && (setgid((gid_t)-2) || setuid((uid_t)-2))) _exit(9);
        char at[PATH_MAX]; snprintf(at, sizeof at, "@%s", rsp); alarm(900); chdir(box);
        char *env[] = {"HOME=/var/empty", "TMPDIR=/private/tmp", "DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1", 0}; execle(cg, cg, at, (char *)0, env); _exit(9);
    }
    int st = 1; while (waitpid(p, &st, 0) < 0 && errno == EINTR) { }
    snprintf(to, sizeof to, "%s%s", out, x->path); snprintf(tmp, sizeof tmp, "%s.new", to);
    if (!st && kind(made) == READY && !mkdirs(to)) {
        int a = open(made, O_RDONLY | O_NOFOLLOW), b = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0644); char *buf = malloc(1 << 20); ssize_t n = -1;
        while (a >= 0 && b >= 0 && (n = read(a, buf, 1 << 20)) > 0) if (write(b, buf, (size_t)n) != n) { n = -1; break; }
        struct timespec t[2] = {x->t, x->t}; struct stat now;
        ok = !n && !futimens(b, t) && !fchmod(b, 0644) && !stat(x->path, &now) && now.st_mtimespec.tv_sec == x->t.tv_sec && now.st_size == x->size && !rename(tmp, to);
        if (!ok) unlink(tmp);
        if (a >= 0) close(a);
        if (b >= 0) close(b);
    }
    unlink(in); unlink(rsp); unlink(made); rmdir(box);
    return !ok;
}
int main(int c, char **v)
{
    if (c < 3) return 2;
    const char *cg = v[1]; char out[PATH_MAX]; umask(022); mkdir(v[2], 0755); if (!realpath(v[2], out)) return 1;
    char *top[] = {out, 0}; FTS *t = fts_open(top, FTS_PHYSICAL | FTS_NOCHDIR, 0); FTSENT *e;              /* what no longer belongs to anything */
    while (t && (e = fts_read(t))) {
        struct stat s;
        if (e->fts_info == FTS_F && (stat(e->fts_path + strlen(out), &s) || s.st_mtimespec.tv_sec != e->fts_statp->st_mtimespec.tv_sec)) unlink(e->fts_path);
        else if (e->fts_info == FTS_DP && e->fts_level > 0) rmdir(e->fts_path);
    }
    if (t) fts_close(t);
    int jobs = (int)sysconf(_SC_NPROCESSORS_ONLN) * 3 / 4, bad = 0; if (jobs < 1) jobs = 1;
    for (int a = 3; a < c; a++) {
        char app[PATH_MAX]; if (!realpath(v[a], app)) continue;
        collect(app);
        size_t base = 0, best = 0; int fw = 0, done = 0, was = 0, run = 0, no = 0;
        for (size_t i = 0; i < nf; i++) fw |= f[i].fw;
        if (!fw) continue;                                                   /* no .NET 10 in it */
        for (size_t i = 0; i < nf; i++) if (!f[i].fw) {                       /* the folder with the most files is where the app keeps its own */
            size_t d = (size_t)(strrchr(f[i].path, '/') + 1 - f[i].path), n = 0;
            if (i && !strncmp(f[i].path, f[i - 1].path, d) && !strchr(f[i - 1].path + d, '/')) continue;
            for (size_t j = 0; j < nf; j++) n += !strncmp(f[j].path, f[i].path, d) && !strchr(f[j].path + d, '/');
            if (n > best) { best = n; base = i; }
        }
        if (best) { size_t d = (size_t)(strrchr(f[base].path, '/') + 1 - f[base].path); char *q = strndup(f[base].path, d); for (size_t j = 0; j < nf; j++) f[j].base = !strncmp(f[j].path, q, d) && !strchr(f[j].path + d, '/'); free(q); }
        qsort(f, nf, sizeof *f, bysize);
        for (size_t i = 0; i <= nf; i++) {
            int st;
            while (run && (run >= jobs || i == nf) && wait(&st) > 0) { run--; if (st) no++; else done++; }
            if (i == nf || f[i].kind != IL || ends(f[i].path, ".resources.dll")) continue;
            char to[PATH_MAX]; struct stat s; snprintf(to, sizeof to, "%s%s", out, f[i].path);
            if (!stat(to, &s) && s.st_mtimespec.tv_sec == f[i].t.tv_sec) { was++; continue; }
            pid_t p = fork(); if (!p) _exit(compile(cg, out, &f[i])); if (p > 0) run++; else no++;
        }
        printf("dotnet: %s: %d files made ready, %d were, %d not possible\n", app, done, was, no); fflush(stdout); bad += no;
    }
    return bad ? 3 : 0;
}

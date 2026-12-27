/* hao's src/loader/idlist.c (MIT), changed: one question is answered without a table of all rows (hao_idlist_find). */
/*
 * hao — the stub-identities and native-identities lists (include/hao/idlist.h).
 * No libhao dependency: also built into libhao_codeid.a for Security.framework.
 */
#include "hao/idlist.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/acl.h>
#include <sys/stat.h>
#include <unistd.h>

#define SYS_DIR "/usr/lib/hao"
#define INSTALLED_DIR "/Library/Application Support/hao"
static const char *const names[] = {"stub-identities", "native-identities"};

static char dir[1024] = SYS_DIR, idir[1024] = INSTALLED_DIR;
static char iroot[1024];                  /* the installed rows' roots are under this ("": /) */
static uid_t owner = 0;                   /* root; the test hook allows the current user */

enum { PATH_MAX_ROW = 1024 };     /* a row's absolute path, with its NUL */

#ifdef HAO_TEST_SWITCHES
void hao_idlist_use_dir_for_test(const char *d)
{
    snprintf(dir, sizeof dir, "%s", d);
    snprintf(idir, sizeof idir, "%s/installed", d);
    owner = getuid();
}
void hao_idlist_installed_root_for_test(const char *root)
{
    snprintf(iroot, sizeof iroot, "%s", root);
}
#endif

/* st is owned by `owner` (or root), not writable by group or others, and path has no extended ACL:
 * the lookup says ENOENT. An ACL that cannot be read (any other error) is not known to be absent. */
static bool safe(const char *path, const struct stat *st)
{
    if ((st->st_uid != owner && st->st_uid != 0) || (st->st_mode & (S_IWGRP | S_IWOTH))) return false;
    errno = 0;
    acl_t a = acl_get_link_np(path, ACL_TYPE_EXTENDED);
    if (a) {
        acl_free(a);
        return false;
    }
    return errno == ENOENT;
}

/* Every directory from / to d (the test hook: d only): a real directory, safe. */
static bool dir_safe(const char *d)
{
    char p[sizeof dir];
    snprintf(p, sizeof p, "%s", d);
    if (p[0] != '/') return false;
    for (char *s = p + strlen(p);; ) {
        struct stat st;
        if (lstat(*p ? p : "/", &st) != 0 || !S_ISDIR(st.st_mode) || !safe(*p ? p : "/", &st)) return false;
        if (!*p || owner != 0) return true;
        while (s > p && *s != '/') s--;
        *s = 0;
    }
}

static int hexv(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}
static const char *hex20(const char *p, const char *e, uint8_t out[20])
{
    if (e - p < 40) return NULL;
    for (int k = 0; k < 20; k++) {
        int hi = hexv(p[2 * k]), lo = hexv(p[2 * k + 1]);
        if (hi < 0 || lo < 0) return NULL;
        out[k] = (uint8_t)(hi << 4 | lo);
    }
    return p + 40;
}
static const char *spaces(const char *p, const char *e)
{
    const char *s = p;
    while (p < e && (*p == ' ' || *p == '\t')) p++;
    return p > s ? p : NULL;
}

/* One line into r and path (absolute); false if it is not a row (skipped). */
static bool parse_row(const char *p, const char *e, hao_idrow *r, char path[PATH_MAX_ROW])
{
    while (e > p && (e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) e--;
    if (!(p = hex20(p, e, r->observed)) || !(p = spaces(p, e)) || !(p = hex20(p, e, r->reference)) || !(p = spaces(p, e)))
        return false;
    const char *a = p;
    while (p < e && *p != ' ' && *p != '\t') p++;
    if (p == a || (size_t)(p - a) >= sizeof r->arch) return false;
    memcpy(r->arch, a, (size_t)(p - a));
    r->arch[p - a] = 0;
    if (!(p = spaces(p, e)) || p == e || *p == '/' || (size_t)(e - p) + 2 > PATH_MAX_ROW) return false;
    path[0] = '/';
    memcpy(path + 1, p, (size_t)(e - p));
    path[e - p + 1] = 0;
    return !strstr(path, "/../") && memcmp(r->observed, r->reference, 20) != 0;
}

/* installed-identities names Apple's developer tools installed after the image only: a path in an
 * Xcode application (/Applications/Xcode*.app/...) or under /Library/Developer/ (tools/hao-prepare-installed) */
static bool installed_path(const char *path)
{
    size_t r = strlen(iroot), len = strlen(path);
    if (strncmp(path, iroot, r) || strstr(path, "/./") || strstr(path, "//") ||
        (len >= 2 && !strcmp(path + len - 2, "/.")) || (len >= 3 && !strcmp(path + len - 3, "/..")))
        return false;
    path += r;
    if (!strncmp(path, "/Library/Developer/", 19)) return path[19] != 0;
    if (strncmp(path, "/Applications/Xcode", 19)) return false;
    const char *slash = strchr(path + 14, '/');
    return slash && slash - (path + 14) >= 9 && !memcmp(slash - 4, ".app", 4) && slash[1] != 0;
}

/* The rows read so far. Counting (v NULL): n rows and used path bytes only. Filling: into v[cap]
 * and pool[pcap], sized by a count of the same files: a file that grew since stops at the room left. */
typedef struct { hao_idrow *v; size_t n, cap; char *pool; size_t used, pcap; } rowset;

static void add_row(rowset *s, const char *p, const char *e, bool installed)
{
    hao_idrow r;
    char path[PATH_MAX_ROW];
    if (p == e || *p == '#' || !parse_row(p, e, &r, path) || (installed && !installed_path(path))) return;
    size_t len = strlen(path) + 1;
    if (s->v) {
        if (s->n == s->cap || len > s->pcap - s->used) return;
        r.installed = installed;
        r.path = memcpy(s->pool + s->used, path, len);
        s->v[s->n] = r;
    }
    s->n++;
    s->used += len;
}

/* A list's text while one question is answered. */
typedef struct { char *text; size_t len; bool installed; } listtext;
enum { NLISTS = sizeof names / sizeof *names + 1 };

/* check: also that nobody but the owner could have written it */
static void read_text(const char *d, const char *name, bool installed, bool check, listtext *t)
{
    char path[sizeof dir + 64];
    *t = (listtext){NULL, 0, installed};
    snprintf(path, sizeof path, "%s/%s", d, name);
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return;
    struct stat st;
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && (!check || safe(path, &st)) && st.st_size <= (16 << 20) &&
        (t->text = malloc((size_t)st.st_size + 1)))
        while (t->len < (size_t)st.st_size) {
            ssize_t k = pread(fd, t->text + t->len, (size_t)st.st_size - t->len, (off_t)t->len);
            if (k < 0 && errno == EINTR) continue;
            if (k <= 0) break;
            t->len += (size_t)k;
        }
    close(fd);
}
static void read_texts(listtext t[NLISTS], bool check)
{
    bool image = !check || dir_safe(dir), inst = !check || dir_safe(idir);
    for (size_t k = 0; k + 1 < NLISTS; k++) if (image) read_text(dir, names[k], false, check, &t[k]);
    if (inst) read_text(idir, "installed-identities", true, check, &t[NLISTS - 1]);
}
static void free_texts(listtext t[NLISTS]) { for (int k = 0; k < NLISTS; k++) free(t[k].text); }

/* the rows whose observed cdhash is want (raw: any line that starts with it) */
static void rows_of(const listtext t[NLISTS], const uint8_t want[20], rowset *s, bool raw)
{
    for (int k = 0; k < NLISTS; k++) {
        const char *p = t[k].text, *end = p + t[k].len;
        while (p && p < end) {
            const char *nl = memchr(p, '\n', (size_t)(end - p)), *e = nl ? nl : end;
            uint8_t h[20];
            if (e - p >= 40 && hexv(p[0]) == want[0] >> 4 && hexv(p[1]) == (want[0] & 15) && hex20(p, e, h) && !memcmp(h, want, 20)) {
                if (raw) s->n++; else add_row(s, p, e, t[k].installed);
            }
            p = e + 1;
        }
    }
}

/* The same answer as from a table of all rows (sorted, no chains, no doubles), without building it: every process asks for
 * its own code here, and most are in no list. */
static hao_idrow *look(const uint8_t h[20])
{
    listtext t[NLISTS] = {{0}};
    rowset c = {0};
    hao_idrow *found = NULL;
    read_texts(t, false);
    rows_of(t, h, &c, true);
    free_texts(t);
    if (!c.n) return NULL;
    memset(t, 0, sizeof t);
    read_texts(t, true);
    c = (rowset){0};
    rows_of(t, h, &c, false);
    rowset s = {malloc((c.n + 1) * sizeof *s.v), 0, c.n, malloc(c.used + 1), 0, c.used};
    if (s.v && s.pool) {
        rows_of(t, h, &s, false);
        /* no chains: a row whose reference is some row's observed cdhash does not count. An image row goes before
         * installed ones, which never change or remove its answer. Two rows of a kind: neither. */
        size_t n[2] = {0, 0}, at[2] = {0, 0}, all[2] = {0, 0};
        for (size_t k = 0; k < s.n; k++) {
            rowset x = {0};
            rows_of(t, s.v[k].reference, &x, false);
            all[s.v[k].installed]++;
            if (!x.n) { n[s.v[k].installed]++; at[s.v[k].installed] = k; }
        }
        if (all[0]) { if (all[0] == 1 && n[0]) found = &s.v[at[0]]; }
        else if (all[1] == 1 && n[1]) found = &s.v[at[1]];
    }
    free_texts(t);
    if (!found) { free(s.v); free(s.pool); }
    return found;
}

const hao_idrow *hao_idlist_find(const uint8_t cdhash[20])
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static struct seen { struct seen *next; uint8_t h[20]; hao_idrow *row; } *seen;
    struct seen *q;
    pthread_mutex_lock(&lock);
    for (q = seen; q && memcmp(q->h, cdhash, 20); ) q = q->next;
    if (!q && (q = malloc(sizeof *q))) {
        memcpy(q->h, cdhash, 20);
        q->row = look(cdhash);
        q->next = seen;
        seen = q;
    }
    pthread_mutex_unlock(&lock);
    return q ? q->row : NULL;
}

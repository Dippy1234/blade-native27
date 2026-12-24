/* Runs efi/picker.c on this computer with pretend firmware. usage: harness OUT.ppm usb|inside "FILE,FILE" KEYS|@X,Y
 * KEYS: r right, l left, e Return, s space, . nothing for a while. @X,Y: a tap. Prints what was started or done; the picture is what is on the screen at the end. */
#include <stdio.h>
#include <stdlib.h>
#define memset p_memset
#define memcpy p_memcpy
#include "../efi/picker.c"
#undef memset
#undef memcpy
#include <string.h>
#include <unistd.h>
enum { WIDE = 2400, HIGH = 1600 };
static Pixel screen[WIDE * HIGH];
static const char *files, *keys, *out;
static int tap_x = -1, tap_y, taps, idle;
static Services boot; static Runtime run; static System sys;
static char drive[1];
static void name8(const W *w, char *c) { while ((*c++ = (char)*w++)) {} }
static void finish(void) {
	FILE *f = fopen(out, "wb");
	fprintf(f, "P6 %d %d 255\n", WIDE, HIGH);
	for (int i = 0; i < WIDE * HIGH; i++) { fputc(screen[i].r, f); fputc(screen[i].g, f); fputc(screen[i].b, f); }
	fclose(f);
	fflush(stdout);
	_exit(0);
}
static U f_close(File *f) { free(f); return 0; }
static U f_read(File *f, U *n, void *to) { (void)f; ((char *)to)[0] = 'x'; *n = 1000; return 0; }
static U f_open(File *d, File **f, const W *name, U a, U b) {
	(void)d; (void)a; (void)b;
	char n[100], *base, list[200];
	name8(name, n); base = strrchr(n, '\\') + 1;
	snprintf(list, sizeof list, ",%s,", files);
	char want[100]; snprintf(want, sizeof want, ",%s,", base);
	if (strncmp(n, "\\EFI\\BLADE27\\", 13) || !strstr(list, want)) return 14;
	*f = calloc(1, sizeof(File)); (*f)->open = f_open; (*f)->close = f_close; (*f)->read = f_read;
	return 0;
}
static U v_open(void *v, void **root) { (void)v; File *f = calloc(1, sizeof *f); f->open = f_open; f->close = f_close; *root = f; return 0; }
static Volume volume = {0, v_open};
static B usb_path[] = {3, 5, 6, 0, 1, 2, 0x7f, 0xff, 4, 0}, own_path[] = {1, 1, 6, 0, 1, 2, 0x7f, 0xff, 4, 0}, *path_of;
static Loaded loaded = {0, 0, 0, drive, 0};
static U blt(void *g, Pixel *p, D op, U sx, U sy, U dx, U dy, U w, U h, U stride) {
	(void)g; (void)sx; (void)sy; if (op != 2) abort();
	U line = stride ? stride / sizeof(Pixel) : w;
	for (U y = 0; y < h; y++) for (U x = 0; x < w; x++) { if (dx + x >= WIDE || dy + y >= HIGH) abort(); screen[(dy + y) * WIDE + dx + x] = p[y * line + x]; }
	return 0;
}
static Info mode_info = {0, WIDE, HIGH, 1, {0}, WIDE}; static Mode mode = {1, 0, &mode_info, 0, 0, 0}; static Gop screen_out = {0, 0, blt, &mode};
static AbsMode abs_mode = {0, 0, 0, 4095, 4095, 0, 0};
static U abs_get(void *a, AbsState *s) {
	(void)a; if (tap_x < 0 || taps > 1) return 6;
	s->x = (U)(tap_x * 4095 + WIDE - 1) / WIDE; s->y = (U)(tap_y * 4095 + HIGH - 1) / HIGH; s->z = 0; s->buttons = taps++ == 0; return 0;
}
static Abs touch_in = {0, abs_get, 0, &abs_mode};
static U handle_protocol(void *h, const Guid *id, void **p) {
	(void)h; *p = 0;
	if (!memcmp(id, &FS_ID, 16)) *p = &volume; else if (!memcmp(id, &PATH_ID, 16)) *p = path_of; else if (!memcmp(id, &LOADED_ID, 16)) *p = &loaded;
	else if (!memcmp(id, &GOP_ID, 16)) *p = &screen_out; else if (!memcmp(id, &ABS_ID, 16)) *p = &touch_in;
	return *p ? 0 : 3;
}
static U locate(U how, const Guid *id, void *k, U *n, void ***h) {
	(void)how; (void)k; if (!memcmp(id, &REL_ID, 16)) return 14;
	*h = malloc(8); (*h)[0] = drive; *n = 1; return 0;
}
static U alloc(D t, U n, void **p) { (void)t; *p = malloc(n); return !*p; }
static U release(void *p) { free(p); return 0; }
static char started[100];
static U load(B b, void *parent, void *path, void *data, U n, void **child) {
	(void)b; (void)parent; if (n != 1000 || *(char *)data != 'x') abort();
	B *p = path; while (p[0] != 4) p += p[2] | p[3] << 8;
	name8((W *)(p + 4), started); *child = drive; return 0;
}
static U start(void *c, U *n, W **w) { (void)c; (void)n; (void)w; printf("start %s%s\n", strrchr(started, '\\') + 1, loaded.options_size == 6 && loaded.options[0] == '-' && loaded.options[1] == 'v' ? " -v" : ""); finish(); return 0; }
static U ok(void) { return 0; }
static U rest(U us) { (void)us; if (++idle > 400) { printf("waits\n"); finish(); } return 0; }
static U key_read(void *in, Key *k) {
	(void)in; if (!*keys || *keys == '@') return 6;
	static int still; if (*keys == '.') { if (++still > 40) { still = 0; keys++; } return 6; }
	char c = *keys++; k->scan = c == 'r' ? 3 : c == 'l' ? 4 : 0; k->unicode = c == 'e' ? '\r' : c == 's' ? ' ' : 0; return 0;
}
static void reset(D how, U a, U b, void *c) { (void)a; (void)b; (void)c; printf(how == 2 ? "shut down\n" : "restart\n"); finish(); }
static Input input = {0, key_read, 0};
int main(int n, char **v) {
	if (n != 5) return 2;
	out = v[1]; path_of = !strcmp(v[2], "usb") ? usb_path : own_path; files = v[3]; keys = v[4];
	if (*keys == '@') sscanf(keys, "@%d,%d", &tap_x, &tap_y);
	boot.slot[5] = alloc; boot.slot[6] = release; boot.slot[16] = handle_protocol; boot.slot[22] = load; boot.slot[23] = start;
	boot.slot[25] = ok; boot.slot[28] = rest; boot.slot[29] = ok; boot.slot[36] = locate; run.slot[10] = reset;
	sys.in = &input; sys.boot = &boot; sys.runtime = &run;
	return (int)efi_main(drive, &sys);
}

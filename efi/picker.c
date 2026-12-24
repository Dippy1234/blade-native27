// The start-up picker, EFI/BOOT/BOOTX64.EFI: like a Mac's. It starts macOS (EFI/BLADE27/MAC.EFI) at once, unless Option (Alt),
// Esc or the space bar is held while it starts (space also shows the hidden "Diagnose Mode", which starts macOS with all its text), or it was itself started from a USB stick: then it shows "Macintosh HD"
// and "Options" (Recovery, EFI/BLADE27/RECOVERY.EFI, found on any drive: today only on the BLADE stick), Shut Down and
// Restart. Arrow keys / Tab and Return, a tap on the touch screen, or the trackpad and its click.
// A stick made by tools/usb_menu.sh has more than one macOS: MAC.EFI is the safe copy of the laptop's kernel (chosen first), TEST.EFI a
// new kernel for the same macOS, MODEL.EFI that one with other boot arguments, NEW.EFI another macOS. Each is shown when its file is on the picker's own drive.
// It only reads files and starts one of the loaders; it writes nothing and changes no firmware setting.
#include "picker_art.h"

typedef unsigned long long U;
typedef unsigned int D;
typedef unsigned short W;
typedef unsigned char B;
typedef long long S;
typedef struct { D a; W b, c; B d[8]; } Guid;
typedef struct { U header[3]; void *slot[44]; } Services;
typedef struct { U header[3]; void *slot[14]; } Runtime;
typedef struct { void *reset; U (*print)(void *, const W *); void *test, *query, *mode, *attr; U (*clear)(void *); } Console;
typedef struct { W scan, unicode; } Key;
typedef struct { void *reset; U (*read)(void *, Key *); void *wait; } Input;
typedef struct { Key key; D shift; B toggle; } KeyData;
typedef struct { void *reset; U (*read)(void *, KeyData *); void *wait; U (*state)(void *, B *); } InputEx;
typedef struct {
	U header[3]; W *vendor; D rev, pad; void *inHandle; Input *in; void *outHandle; Console *out; void *errHandle, *err;
	Runtime *runtime; Services *boot;
} System;
typedef struct { D version, width, height, format, mask[4], stride; } Info;
typedef struct { D max, index; Info *info; U size, base, bytes; } Mode;
typedef struct { B b, g, r, x; } Pixel;
typedef struct { void *query, *set; U (*blt)(void *, Pixel *, D, U, U, U, U, U, U, U); Mode *mode; } Gop;
typedef struct { U revision; U (*open)(void *, void **); } Volume;
typedef struct File File;
struct File { U revision; U (*open)(File *, File **, const W *, U, U); U (*close)(File *); void *del; U (*read)(File *, U *, void *); };
typedef struct { U minx, miny, minz, maxx, maxy, maxz; D attributes; } AbsMode;
typedef struct { U x, y, z; D buttons; } AbsState;
typedef struct { void *reset; U (*get)(void *, AbsState *); void *wait; AbsMode *mode; } Abs;
typedef struct { U resx, resy, resz; B left, right; } RelMode;
typedef struct { int dx, dy, dz; B left, right; } RelState;
typedef struct { void *reset; U (*get)(void *, RelState *); void *wait; RelMode *mode; } Rel;
typedef struct { D revision; void *parent, *system, *device, *path, *reserved; D options_size; const W *options; } Loaded;

#define CALL(n, type) ((type)bs->slot[n])
static Services *bs;
static System *st;
static void *self;

static const Guid GOP_ID = {0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}};
static const Guid FS_ID = {0x964e5b22, 0x6459, 0x11d2, {0x8e, 0x39, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static const Guid PATH_ID = {0x09576e91, 0x6d3f, 0x11d2, {0x8e, 0x39, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static const Guid LOADED_ID = {0x5b1b31a1, 0x9562, 0x11d2, {0x8e, 0x3f, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static const Guid INEX_ID = {0xdd9e7534, 0x7762, 0x4698, {0x8c, 0x14, 0xf5, 0x85, 0x17, 0xa6, 0x25, 0xaa}};
static const Guid ABS_ID = {0x8d59d32b, 0xc655, 0x4ae9, {0x9b, 0x15, 0xf2, 0x59, 0x04, 0x99, 0x2a, 0x43}};
static const Guid REL_ID = {0x31878c87, 0x0b75, 0x11d5, {0x9a, 0x4f, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d}};

// Clang may call these for copies and clears.
void *memset(void *to, int value, U n) { volatile B *p = to; while (n--) *p++ = (B)value; return to; }
void *memcpy(void *to, const void *from, U n) { volatile B *p = to; const B *q = from; while (n--) *p++ = *q++; return to; }

static void *protocol(void *handle, const Guid *id)
{
	void *out = 0;
	return CALL(16, U (*)(void *, const Guid *, void **))(handle, id, &out) ? 0 : out;
}
static void *first(const Guid *id)
{
	U n = 0;
	void **handles = 0;
	if (CALL(36, U (*)(U, const Guid *, void *, U *, void ***))(2, id, 0, &n, &handles) || !n) return 0;
	void *p = protocol(handles[0], id);
	CALL(6, U (*)(void *))(handles);
	return p;
}
static void sleep_ms(U ms) { CALL(28, U (*)(U))(ms * 1000); }

// ---- the two loaders ----
static int on_usb(void *device)
{
	B *p = protocol(device, &PATH_ID);
	for (int i = 0; p && i < 64 && !(p[0] == 0x7f && p[1] == 0xff); i++) {
		if (p[0] == 3 && p[1] == 5) return 1;
		W len = (W)(p[2] | p[3] << 8);
		if (len < 4) break;
		p += len;
	}
	return 0;
}
static int has_file(void *device, const W *name)
{
	Volume *v = protocol(device, &FS_ID);
	File *root = 0, *f = 0;
	if (!v || v->open(v, (void **)&root) || !root) return 0;
	int found = !root->open(root, &f, name, 1, 0) && f;
	if (found) f->close(f);
	root->close(root);
	return found;
}
static const W MAC[] = L"\\EFI\\BLADE27\\MAC.EFI", RECOVERY[] = L"\\EFI\\BLADE27\\RECOVERY.EFI";
static void *mac_on, *recovery_on;
static const struct { const W *file; const struct picker_art *name, *note; } SYSTEMS[] = {
	{MAC, &art_safe, &art_safenote},
	{L"\\EFI\\BLADE27\\TEST.EFI", &art_test, &art_testnote},
	{L"\\EFI\\BLADE27\\MODEL.EFI", &art_model, &art_modelnote},
	{L"\\EFI\\BLADE27\\NEW.EFI", &art_new, &art_newnote},
};
enum { SYSTEM_COUNT = sizeof(SYSTEMS) / sizeof(SYSTEMS[0]) };
static void *system_on[SYSTEM_COUNT];
static int items[SYSTEM_COUNT + 4], icons;        // what each item is; the first <icons> are the large ones
static int count;
static int hidden = 1;           // Diagnose Mode; the space bar shows and hides it, as in OpenCore

// Own drive first (the stick holds the newest when it was just written), then one that is not USB, then any.
static void find_loaders(void *own)
{
	U n = 0;
	void **handles = 0;
	if (has_file(own, MAC)) mac_on = own;
	if (has_file(own, RECOVERY)) recovery_on = own;
	if (CALL(36, U (*)(U, const Guid *, void *, U *, void ***))(2, &FS_ID, 0, &n, &handles)) return;
	for (int pass = 0; pass < 2; pass++) {
		for (U i = 0; i < n; i++) {
			if (pass == 0 && on_usb(handles[i])) continue;
			if (!mac_on && has_file(handles[i], MAC)) mac_on = handles[i];
			if (!recovery_on && has_file(handles[i], RECOVERY)) recovery_on = handles[i];
		}
	}
	CALL(6, U (*)(void *))(handles);
}

// Starts \EFI\BLADE27\<name> from that drive, with its full device path so it finds its own drive and kernel file.
// Returns only if it could not be started or gave up.
static void launch(void *device, const W *name, int text)
{
	Volume *v = protocol(device, &FS_ID);
	B *path = protocol(device, &PATH_ID);
	File *root = 0, *f = 0;
	if (!v || !path || v->open(v, (void **)&root) || !root) return;
	if (root->open(root, &f, name, 1, 0) || !f) { root->close(root); return; }
	U size = 4 << 20;
	B *buffer = 0;
	if (CALL(5, U (*)(D, U, void **))(2, size, (void **)&buffer)) { f->close(f); root->close(root); return; }
	U got = size;
	U failed = f->read(f, &got, buffer);
	f->close(f);
	root->close(root);
	if (failed || !got || got == size) { CALL(6, U (*)(void *))(buffer); return; }

	U head = 0;                                     // the drive's own path, without its end node
	while (head < 4096 && !(path[head] == 0x7f && path[head + 1] == 0xff)) {
		W len = (W)(path[head + 2] | path[head + 3] << 8);
		if (len < 4) { CALL(6, U (*)(void *))(buffer); return; }
		head += len;
	}
	U chars = 0;
	while (name[chars]) chars++;
	U node = 4 + 2 * (chars + 1), total = head + node + 4;
	B *full = 0;
	if (CALL(5, U (*)(D, U, void **))(2, total, (void **)&full)) { CALL(6, U (*)(void *))(buffer); return; }
	memcpy(full, path, head);
	full[head] = 4; full[head + 1] = 4; full[head + 2] = (B)node; full[head + 3] = (B)(node >> 8);
	memcpy(full + head + 4, name, 2 * (chars + 1));
	full[head + node] = 0x7f; full[head + node + 1] = 0xff; full[head + node + 2] = 4; full[head + node + 3] = 0;

	void *child = 0;
	U r = CALL(22, U (*)(B, void *, void *, void *, U, void **))(0, self, full, buffer, got, &child);
	CALL(6, U (*)(void *))(buffer);
	CALL(6, U (*)(void *))(full);
	if (r || !child) return;
	static const W VERBOSE[] = L"-v";               // read by efi/quiet.h; an older loader does not look
	Loaded *options = text ? protocol(child, &LOADED_ID) : 0;
	if (options) { options->options = VERBOSE; options->options_size = sizeof(VERBOSE); }
	CALL(23, U (*)(void *, U *, W **))(child, 0, 0);
	CALL(25, U (*)(void *))(child);
}

// ---- the screen ----
static Gop *gop;
static Pixel *scene;                    // the picture without the pointer
static U width, height;
static int selected, message;    // message: 0 none, 1 starting, 2 failed
static S pointer_x = -1, pointer_y = -1;

static void fill(S x0, S y0, S x1, S y1, Pixel c, S radius)
{
	for (S y = y0 < 0 ? 0 : y0; y < y1 && y < (S)height; y++)
		for (S x = x0 < 0 ? 0 : x0; x < x1 && x < (S)width; x++) {
			S dx = x < x0 + radius ? x0 + radius - x : x >= x1 - radius ? x - (x1 - radius - 1) : 0;
			S dy = y < y0 + radius ? y0 + radius - y : y >= y1 - radius ? y - (y1 - radius - 1) : 0;
			if (dx * dx + dy * dy <= radius * radius) scene[y * width + x] = c;
		}
}
static void put(const struct picker_art *a, S cx, S cy)
{
	S x0 = cx - (S)a->w / 2, y0 = cy - (S)a->h / 2;
	for (S y = 0; y < (S)a->h; y++)
		for (S x = 0; x < (S)a->w; x++) {
			S X = x0 + x, Y = y0 + y;
			if (X < 0 || Y < 0 || X >= (S)width || Y >= (S)height) continue;
			const unsigned char *p = a->px + 4 * (y * a->w + x);
			Pixel *o = &scene[Y * width + X];
			o->r = (B)((p[0] * p[3] + o->r * (255 - p[3])) / 255);
			o->g = (B)((p[1] * p[3] + o->g * (255 - p[3])) / 255);
			o->b = (B)((p[2] * p[3] + o->b * (255 - p[3])) / 255);
		}
}

// Items: the systems found (0 to SYSTEM_COUNT - 1), Options (only with a Recovery loader), then Shut Down and Restart.
enum { OPTIONS_ITEM = SYSTEM_COUNT, DIAGNOSE_ITEM, SHUTDOWN_ITEM, RESTART_ITEM };
static void make_items(void *own)
{
	system_on[0] = mac_on;
	for (int i = 1; i < SYSTEM_COUNT; i++) if (own && has_file(own, SYSTEMS[i].file)) system_on[i] = own;
	count = 0;
	for (int i = 0; i < SYSTEM_COUNT; i++) if (i == 0 || system_on[i]) items[count++] = i;
	if (recovery_on) items[count++] = OPTIONS_ITEM;
	if (!hidden && mac_on) items[count++] = DIAGNOSE_ITEM;
	icons = count;
	items[count++] = SHUTDOWN_ITEM;
	items[count++] = RESTART_ITEM;
}
static S icon_x(int i)
{
	S step = (S)width / icons < 360 ? (S)width / icons : 360;
	return (S)width / 2 + (2 * i - (icons - 1)) * step / 2;
}
static void item_box(int i, S *x0, S *y0, S *x1, S *y1)
{
	S cx = (S)width / 2, cy = (S)height * 45 / 100;
	if (i < icons) {
		*x0 = icon_x(i) - 130; *x1 = icon_x(i) + 130; *y0 = cy - 130; *y1 = cy + 190;
	} else {
		S at = items[i] == SHUTDOWN_ITEM ? cx - 70 : cx + 70;
		*x0 = at - 62; *x1 = at + 62; *y0 = (S)height - 270; *y1 = (S)height - 145;
	}
}
static void show_pointer(void);
static void draw(void)
{
	const Pixel black = {0, 0, 0, 0}, mark = {60, 58, 58, 0};
	fill(0, 0, (S)width, (S)height, black, 0);
	S x0, y0, x1, y1;
	item_box(selected, &x0, &y0, &x1, &y1);
	fill(x0, y0, x1, y1, mark, 18);
	S cx = (S)width / 2, cy = (S)height * 45 / 100;
	int several = icons > (recovery_on ? 2 : 1) + (!hidden && mac_on);
	for (int i = 0; i < icons; i++) {
		if (items[i] == OPTIONS_ITEM) {
			put(&art_gear, icon_x(i), cy);
			put(&art_options, icon_x(i), cy + 130);
			continue;
		}
		if (items[i] == DIAGNOSE_ITEM) {
			put(&art_drive, icon_x(i), cy);
			put(&art_diagnose, icon_x(i), cy + 130);
			put(&art_diagnosenote, icon_x(i), cy + 166);
			continue;
		}
		put(&art_drive, icon_x(i), cy);
		put(several ? SYSTEMS[items[i]].name : &art_mac, icon_x(i), cy + 130);
		if (several) put(SYSTEMS[items[i]].note, icon_x(i), cy + 166);
	}
	put(&art_power, cx - 70, (S)height - 220);
	put(&art_shutdown, cx - 70, (S)height - 165);
	put(&art_restart, cx + 70, (S)height - 220);
	put(&art_restartlabel, cx + 70, (S)height - 165);
	if (message == 1) put(&art_starting, cx, cy + 250);
	else if (message == 2) put(&art_failed, cx, cy + 250);
	else if (!recovery_on) put(&art_nostick, cx, cy + 250);
	gop->blt(gop, scene, 2, 0, 0, 0, 0, width, height, 0);
	show_pointer();
}

// The trackpad's pointer: a small arrow drawn over a copy of the scene, so moving it redraws only its own square.
enum { ARROW = 24 };
static S drawn_x = -1, drawn_y = -1;
static void show_pointer(void)
{
	static Pixel box[ARROW * ARROW];
	if (drawn_x >= 0 && drawn_x + ARROW <= (S)width && drawn_y + ARROW <= (S)height)
		gop->blt(gop, scene + drawn_y * width + drawn_x, 2, 0, 0, (U)drawn_x, (U)drawn_y, ARROW, ARROW, width * sizeof(Pixel));
	drawn_x = -1;
	if (pointer_x < 0 || pointer_x + ARROW > (S)width || pointer_y + ARROW > (S)height) return;
	for (S y = 0; y < ARROW; y++)
		for (S x = 0; x < ARROW; x++) {
			Pixel p = scene[(pointer_y + y) * width + pointer_x + x];
			if (x <= y * 2 / 3 && y < 20) p = (x == 0 || x == y * 2 / 3 || y == 19) ? (Pixel){0, 0, 0, 0} : (Pixel){255, 255, 255, 0};
			box[y * ARROW + x] = p;
		}
	gop->blt(gop, box, 2, 0, 0, (U)pointer_x, (U)pointer_y, ARROW, ARROW, 0);
	drawn_x = pointer_x;
	drawn_y = pointer_y;
}
static int item_at(S x, S y)
{
	for (int i = 0; i < count; i++) {
		S x0, y0, x1, y1;
		item_box(i, &x0, &y0, &x1, &y1);
		if (x >= x0 && x < x1 && y >= y0 && y < y1) return i;
	}
	return -1;
}

// ---- choosing ----
static void choose(int i)
{
	int kind = items[i];
	if (kind == SHUTDOWN_ITEM || kind == RESTART_ITEM)
		((void (*)(D, U, U, void *))st->runtime->slot[10])(kind == SHUTDOWN_ITEM ? 2 : 0, 0, 0, 0);
	void *device = kind == OPTIONS_ITEM ? recovery_on : kind == DIAGNOSE_ITEM ? mac_on : system_on[kind];
	if (!device) return;
	message = 1;
	draw();
	CALL(6, U (*)(void *))(scene);           // nothing of the picker's stays where the kernel may need memory
	scene = 0;
	launch(device, kind == OPTIONS_ITEM ? RECOVERY : kind == DIAGNOSE_ITEM ? MAC : SYSTEMS[kind].file, kind == DIAGNOSE_ITEM);
	if (CALL(5, U (*)(D, U, void **))(2, width * height * sizeof(Pixel), (void **)&scene)) return;
	message = 2;                            // only here when it did not start
	draw();
}

static int held(InputEx *ex)
{
	B exposed = 0xc0;                        // report Option/Alt on its own, where the firmware can
	if (ex && ex->state) ex->state(ex, &exposed);
	for (int t = 0; t < 50; t++) {           // 0.5 s
		KeyData k = {0};
		if (ex ? !ex->read(ex, &k) : !st->in->read(st->in, &k.key)) {
			if ((k.shift & 0x80000000u) && (k.shift & 0x30)) return 1;      // Alt, either side
			if (k.key.unicode == ' ') hidden = 0;
			if (k.key.scan == 0x17 || k.key.unicode == ' ') return 1;        // Esc, space
		}
		sleep_ms(10);
	}
	return 0;
}

U efi_main(void *image, System *system)
{
	st = system;
	bs = system->boot;
	self = image;
	CALL(29, U (*)(U, U, U, void *))(0, 0, 0, 0);            // no firmware watchdog while the picker waits
	Loaded *li = protocol(image, &LOADED_ID);
	void *own = li ? li->device : 0;
	if (own) find_loaders(own);
	InputEx *ex = protocol(st->inHandle, &INEX_ID);

	if (mac_on && mac_on == own && !on_usb(own) && !held(ex)) {      // by itself only from its own drive, never one that happens to be plugged in
		launch(mac_on, MAC, 0);
		message = 2;                            // only here when macOS could not be started
	}
	gop = first(&GOP_ID);
	if (!gop || !gop->mode || !gop->mode->info) {
		st->out->print(st->out, L"Blade Native 27: no screen for the picker. Starting macOS...\r\n");
		if (mac_on == own) launch(mac_on, MAC, 0);
		return 1;
	}
	width = gop->mode->info->width;
	height = gop->mode->info->height;
	if (CALL(5, U (*)(D, U, void **))(2, width * height * sizeof(Pixel), (void **)&scene)) return 1;
	make_items(own);
	selected = 0;
	draw();

	Abs *touch = first(&ABS_ID);
	Rel *pad = first(&REL_ID);
	int touching = 0;
	S touch_x = 0, touch_y = 0;
	B was_down = 0;
	for (int idle = 0;; idle++) {           // 10 ms steps since the last key
		Key k;
		if (!st->in->read(st->in, &k)) {
			if (k.scan == 3 || k.scan == 2 || k.unicode == '\t') { selected = (selected + 1) % count; draw(); }
			else if (k.scan == 4 || k.scan == 1) { selected = (selected + count - 1) % count; draw(); }
			else if (k.unicode == '\r') choose(selected);
			else if (k.unicode == ' ' && idle > 30) { hidden = !hidden; make_items(own); selected = 0; draw(); }     // not the repeats of a held key
			idle = 0;
		}
		AbsState a;
		if (touch && touch->mode && !touch->get(touch, &a) && touch->mode->maxx > touch->mode->minx &&
		    touch->mode->maxy > touch->mode->miny) {
			touch_x = (S)((a.x - touch->mode->minx) * width / (touch->mode->maxx - touch->mode->minx));
			touch_y = (S)((a.y - touch->mode->miny) * height / (touch->mode->maxy - touch->mode->miny));
			if (a.buttons & 1) touching = 1;
			else if (touching) {                // a tap: on lifting the finger
				touching = 0;
				int i = item_at(touch_x, touch_y);
				if (i >= 0) { selected = i; draw(); choose(i); }
			}
		}
		RelState r;
		if (pad && pad->mode && !pad->get(pad, &r)) {
			U rx = pad->mode->resx ? pad->mode->resx : 1, ry = pad->mode->resy ? pad->mode->resy : 1;
			if (pointer_x < 0) { pointer_x = (S)width / 2; pointer_y = (S)height / 2; }
			pointer_x += (S)r.dx * 400 / (S)rx;
			pointer_y += (S)r.dy * 400 / (S)ry;
			pointer_x = pointer_x < 0 ? 0 : pointer_x > (S)width - ARROW ? (S)width - ARROW : pointer_x;
			pointer_y = pointer_y < 0 ? 0 : pointer_y > (S)height - ARROW ? (S)height - ARROW : pointer_y;
			int i = item_at(pointer_x, pointer_y);
			if (i >= 0 && i != selected) { selected = i; draw(); }
			else show_pointer();
			if (was_down && !r.left && i >= 0) choose(i);
			was_down = r.left;
		}
		sleep_ms(10);
	}
}

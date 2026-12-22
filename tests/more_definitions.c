// Are the lines of tools/more_definitions.py right? ECHO: an Intel library with functions of those names that print what they are given.
// Without ECHO: the ARM program that calls them as 27.3.1's MenuBarAgent does (rectangle, scale, point; radius after the rectangle).
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>
typedef struct { double x, y; } Point; typedef struct { Point o, s; } Rect;
typedef struct { unsigned size, valid, number; float scale; double x, y; void *layer; } Cursor;
#ifdef ECHO
Cursor SLSCopyLegacyCursorData(unsigned id, unsigned number) { return (Cursor){1, 1, id * 1000 + number, 2.5f, 3.25, 4.75, (void *)0x1234}; }
bool SLSLegacyCursorDataTransformLayerToISpace(const Cursor *c, Rect r, double scale, Point p, Rect *out, double *s) {
	printf("turn %u %.2f %.2f | %g %g %g %g | %g | %g %g\n", c->number, c->scale, c->y, r.o.x, r.o.y, r.s.x, r.s.y, scale, p.x, p.y); fflush(stdout);
	*out = (Rect){{r.o.x + 1, r.o.y + 1}, {r.s.x + 1, r.s.y + 1}}; *s = scale * 2; return p.x > 0; }
Rect CAContentIntersectorGetTopLevelRect(void *i) { return (Rect){{1, 2}, {3, i ? 4 : 0}}; }
unsigned CAContentIntersectorIntersectsLayer(void *i, void *layer, Rect r, float radius) {
	printf("meets %d %d | %g %g %g %g | %g\n", i != 0, layer != 0, r.o.x, r.o.y, r.s.x, r.s.y, radius); fflush(stdout); return 0x6000 | (radius > 1); }   // rubbish above the answer
#else
int main(int argc, char **argv) {
	void *h = dlopen(argv[1], RTLD_NOW); if (!h) return puts(dlerror()), 2;
	Cursor (*copy)(unsigned, unsigned) = dlsym(h, "SLSCopyLegacyCursorData");
	bool (*turn)(const Cursor *, Rect, double, Point, Rect *, double *) = dlsym(h, "SLSLegacyCursorDataTransformLayerToISpace");
	Rect (*top)(void *) = dlsym(h, "CAContentIntersectorGetTopLevelRect"); bool (*meets)(void *, void *, Rect, float) = dlsym(h, "CAContentIntersectorIntersectsLayer");
	Cursor c = copy(12, 34); printf("copy %u %u %u %g %g %g %p\n", c.size, c.valid, c.number, c.scale, c.x, c.y, c.layer); fflush(stdout);
	Rect r; double s; int ok = turn(&c, (Rect){{10, 20}, {30, 40}}, 3.5, (Point){100, 200}, &r, &s); printf("turned %d %g %g %g %g %g\n", ok, r.o.x, r.o.y, r.s.x, r.s.y, s); fflush(stdout);
	r = top(&c); printf("top %g %g %g %g\n", r.o.x, r.o.y, r.s.x, r.s.y); fflush(stdout);
	int a = meets(&c, 0, (Rect){{5, 6}, {7, 8}}, 1.5f), b = meets(&c, 0, (Rect){{5, 6}, {7, 8}}, 0.5f); printf("met %d %d\n", a, b); return 0; }
#endif

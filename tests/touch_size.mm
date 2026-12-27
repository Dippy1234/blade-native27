// touch/touch_size.h on a stand-in with SkyLight's method, and its shape check on SkyLight's own class (never called).
#include "../touch/touch_size.h"
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
static BladeGeometry answer;
@interface StandIn : NSObject
@end
@implementation StandIn
@end
@interface Other : NSObject
@end
@implementation Other
@end
static BladeGeometry standIn(id, SEL, id) { return answer; }
static int bad;
#define CHECK(x) do { if (!(x)) { bad++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static BladeGeometry ask(double w, double h) {
	answer = { { w, h }, 2, 0, { { 0, 0 }, { 1, 1 } } };
	SEL s = sel_registerName("geometryForDisplayUUID:");
	return ((BladeGeometryCall)class_getMethodImplementation_stret(StandIn.class, s))([StandIn new], s, @"x");
}
int main() {
	const char *shape = "{?={CGSize=dd}dC{CGRect={CGPoint=dd}{CGSize=dd}}}24@0:8@16";
	SEL s = sel_registerName("geometryForDisplayUUID:");
	CHECK(bladeGeometryInstall(nil) == 0);
	CHECK(bladeTouchWanted());
	CHECK(bladeGeometryInstall(NSObject.class) == 0);
	class_addMethod(Other.class, s, (IMP)standIn, "d24@0:8@16");      // another shape: left alone
	CHECK(bladeGeometryInstall(Other.class) == 0);
	CHECK(class_getMethodImplementation(Other.class, s) == (IMP)standIn);
	class_addMethod(StandIn.class, s, (IMP)standIn, shape);
	CHECK(bladeGeometryInstall(StandIn.class) == 1);
	const double blank = 4294967295.0;
	CHECK(ask(blank, blank).size.width == blank);                   // no picture yet: as it was
	gBladePicture = 2880ull << 32 | 1920;
	BladeGeometry g = ask(blank, blank);
	CHECK(g.size.width == 2880 && g.size.height == 1920 && g.scale == 2 && g.turn == 0 && g.unit.size.width == 1 && g.unit.size.height == 1);
	gBladeTurn = 0x30;                                              // on its edge
	g = ask(blank, blank);
	CHECK(g.size.width == 1920 && g.size.height == 2880 && g.turn == 0);
	gBladeTurn = 0x60;
	CHECK(ask(blank, blank).size.width == 2880);
	gBladeTurn = 0;
	CHECK(ask(3024, 1964).size.width == 3024);                      // filled in: never changed
	CHECK(ask(0, 0).size.height == 1920 && ask(NAN, NAN).size.width == 2880);
	// The finger of 18:49:28, as BackBoard places it: it was 81395712 before.
	double x = round(2484.0 / 65536 * ask(blank, blank).size.width) / 2;
	CHECK(x > 0 && x < 1440);
	printf("the finger at 81395712 is now at %.1f of 1440\n", x);
	dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW);
	Class real = objc_getClass("WSDisplayRenderSpace");
	int fits = bladeGeometryInstall(real);
	printf("this macOS's own class: %s\n", !real ? "missing" : fits ? "fits" : "another shape");
	CHECK(fits == 1);
	puts(bad ? "FAILED" : "all checks passed");
	return bad != 0;
}

// SPDX-License-Identifier: GPL-2.0-only
// The screen's size for macOS's touch code. Runs inside WindowServer, in BladeMetal.bundle (tools/metal_bundle.py).
//
// BackBoard multiplies a finger's place (0 to 1) by the size from -[WSDisplayRenderSpace geometryForDisplayUUID:]. SkyLight
// knows that size only for the displays it drives through CADisplay. For an IOFramebuffer screen (ours) it answers
// 4294967295 x 4294967295, "not filled in", so every touch lands far outside the screen and no window gets it (seen in
// SkyLight's own log, 26B131, 2026-12-21). Here that one answer gets the size of the picture that is on the screen.
// An answer that is filled in is never changed. Another shape of the method: nothing is touched.
// Boot argument blade-touch=0 (the old fake trackpad): nothing is touched either.
#pragma once
#import <Foundation/Foundation.h>
#include <atomic>
#include <objc/runtime.h>
#include <string.h>
#include <sys/sysctl.h>

struct BladeGeometry { CGSize size; double scale; unsigned char turn; CGRect unit; };
static_assert(sizeof(BladeGeometry) == 64, "SkyLight's struct");
typedef BladeGeometry (*BladeGeometryCall)(id, SEL, id);
static BladeGeometryCall gBladeGeometry;
static std::atomic<uint32_t> gBladeTurn;            // IOFBTransform of the laptop's screen; the touch driver turns the fingers' places itself
static void (*gBladeLook)();                        // reads it anew
static std::atomic<uint64_t> gBladePicture;         // width << 32 | height, in pixels

static bool bladeBlank(double v) { return !(v >= 1 && v <= 65536); }       // also true for "not a number"

static BladeGeometry bladeGeometry(id self, SEL name, id display) {
	BladeGeometry g = gBladeGeometry(self, name, display);
	const uint64_t picture = gBladePicture.load(std::memory_order_relaxed);
	if (picture && bladeBlank(g.size.width) && bladeBlank(g.size.height)) {
		if (gBladeLook) gBladeLook();
		const uint32_t turn = gBladeTurn.load(std::memory_order_relaxed);
		const double width = (double)(picture >> 32), height = (double)(uint32_t)picture;
		g.size = turn & 0x10 ? CGSizeMake(height, width) : CGSizeMake(width, height);
		if (turn) g.turn = 0;
	}
	return g;
}

// 1: in place. 0: this macOS has no such method, or it has another shape.
static int bladeGeometryInstall(Class space) {
	Method m = space ? class_getInstanceMethod(space, sel_registerName("geometryForDisplayUUID:")) : nullptr;
	const char *shape = m ? method_getTypeEncoding(m) : nullptr;
	if (!shape || strcmp(shape, "{?={CGSize=dd}dC{CGRect={CGPoint=dd}{CGSize=dd}}}24@0:8@16")) return 0;
	gBladeGeometry = (BladeGeometryCall)method_getImplementation(m);
	std::atomic_thread_fence(std::memory_order_seq_cst);
	method_setImplementation(m, (IMP)bladeGeometry);
	return 1;
}

static bool bladeTouchWanted() {
	char args[1024] = {};
	size_t size = sizeof(args) - 1;
	return sysctlbyname("kern.bootargs", args, &size, nullptr, 0) != 0 || !strstr(args, "blade-touch=0");
}

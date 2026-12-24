// The second and third display pipe: one of WindowServer's pictures onto its outside monitor (thunder/kext/outside.h). On fSwapLoop's thread, with fLock held.
extern volatile uint32_t bladeCopyTurned[2];          // BladeOutside.cpp: macOS turns this screen's pictures

void XnuDisplayPipeUserClient::outsideRate()
{
	BladeOutsideScreen screen;
	if (!fAccel->fOutside[fNumber].screen(fNumber, &screen) || !screen.timing.khz) return;
	const uint64_t period = (uint64_t)screen.timing.across_all * screen.timing.down_all * 1000000 / screen.timing.khz;
	if (!period || period == fVBLPeriodNs) return;
	fVBLPeriodNs = period;                  // another monitor can have been plugged in
	fRefreshHz = (uint32_t)((1000000000ULL + period / 2) / period);
	nanoseconds_to_absolutetime(period, &fVBLDelta);
}

// After a picture was handed to the chip without a copy, and without fLock: until the chip has turned to it, WindowServer must not hear that it is shown,
// because it then draws into the one before.
void XnuDisplayPipeUserClient::outsideLatch()
{
	if (!fOutside) {                        // the laptop's screen (rootprobe/flip.inc)
		for (uint32_t i = 0; i < 50 && !bladeFlip.settled(); i++) IOSleep(1);
		return;
	}
	for (uint32_t i = 0; i < 50 && !fAccel->fOutside[fNumber].settled(fNumber); i++) {
		const uint64_t left = i ? 0 : fAccel->fOutside[fNumber].until(fNumber, fVBLPeriodNs, true);
		IOSleep(left > 2000000 && left < 50000000 ? (unsigned)(left / 1000000) : 1);
	}
}

// Is WindowServer drawing into the picture that is on the screen now? Then its pictures are not safe to show without a copy.
void XnuDisplayPipeUserClient::outsideWatchLive(uint32_t surfaceID)
{
	bool wrong = fDirectLast && surfaceID == fDirectLast;
	if (fDirectLast && !wrong) {
		uint32_t unused = 0;
		IOSurface *last = ioSurfaceRootLookup(fSurfaceRoot, fDirectLast, fTask);
		if (last) {
			OSObject *value = ioSurfaceCopyValue(last, "XnuDisplayPending", &unused);
			wrong = value == kOSBooleanTrue;
			OSSafeReleaseNULL(value);
			reinterpret_cast<OSObject *>(last)->release();
		}
	}
	if (!wrong) return;
	fDirectWrong++;
	if (!(fDirectWrong & (fDirectWrong - 1)))
		IOLog("blade-%s: screen %u: drawn into while shown (%u times)%s\n", fOutside ? "outside" : "panel", fNumber + 1, fDirectWrong, fDirectWrong >= 8 ? ", copied from now on" : "");
}

void XnuDisplayPipeUserClient::outsideShow(IOSurface *surface, uint32_t surfaceID)
{
	outsideRate();
	struct Count { uint32_t useless, refused, shown; uint64_t took, told, most, last, gap; };
	static Count counts[2];                 // each only on its own pipe's thread
	uint32_t &useless = counts[fNumber].useless, &refused = counts[fNumber].refused, &shown = counts[fNumber].shown;
	uint64_t &took = counts[fNumber].took, &told = counts[fNumber].told;
	const uint32_t format = ioSurfacePixelFormat(surface);
	const uint64_t across = ioSurfaceWidth(surface), down = ioSurfaceHeight(surface);
	uint64_t row = ioSurfaceBytesPerRow(surface), base = ioSurfaceBaseOffset(surface);
	IOMemoryDescriptor *memory = ioSurfaceMemory(surface);
	const bool plain = format == kFormatBGRA, ten = format == kFormatL10R, packed = format == kFormatLosslessBGRA;
	if (packed && ioSurfacePlaneCount(surface) >= 1 && ioSurfacePlaneBytesPerElement(surface, 0) == 4) {
		base = ioSurfacePlaneOffset(surface, 0);
		row = ioSurfacePlaneBytesPerRow(surface, 0);
	}
	uint64_t &most = counts[fNumber].most, &last = counts[fNumber].last, &gap = counts[fNumber].gap;
	const uint64_t start = mach_absolute_time();
	uint32_t to_row = 0;
	const uint8_t *from = memory && (plain || ten || packed) && across && down && across <= 16384 && down <= 16384 &&
	    row >= across * 4 && base <= memory->getLength() && down <= (memory->getLength() - base) / row ? mapSurface(surface, memory) : nullptr;
	bool direct = false;
	// A turned picture comes from a pool of CoreDisplay's own, which lets go of the one before as soon as the next is drawn (DisplaySurface::AccessComplete),
	// not when the screen has left it: it would be drawn into while it is shown. So a turned screen gets copies.
	const bool turned = bladeCopyTurned[fNumber & 1] != 0;
	if (turned) fDirectWrong = 0;           // what went wrong while turned says nothing about the screen when it is straight again
	if (from && plain && !turned) {
		outsideWatchLive(surfaceID);
		if (fDirectWrong < 8) {
			bladeForget(from + base, row * down);           // the screen reads memory, not the processor's cache
			direct = fAccel->fOutside[fNumber].direct(fNumber, memory, base, (uint32_t)across, (uint32_t)down, row);
		}
	}
	fDirectLast = direct ? surfaceID : 0;
	fLatch = direct;
	uint8_t *to = from && !direct ? fAccel->fOutside[fNumber].begin(fNumber, (uint32_t)across, (uint32_t)down, &to_row) : nullptr;
	if (!to && !direct) {
		refused++;
		if (!(refused & (refused - 1)))
			IOLog("blade-outside: screen %u: picture %llux%llu format %#x not shown (%u times)\n", fNumber + 1, (unsigned long long)across, (unsigned long long)down, format, refused);
		return;
	}
	if (direct) {
	} else if (!ten) {
		bladePictureCopy(to, to_row, from + base, row, across * 4, down, [](unsigned ms) { IOSleep(ms); }, &useless);
	} else {
		uint32_t line[256];
		for (uint64_t y = 0; y < down; y++) {
			const uint32_t *s = (const uint32_t *)(from + base + y * row);
			for (uint64_t x = 0; x < across; x += 256) {
				const uint64_t n = across - x < 256 ? across - x : 256;
				for (uint64_t i = 0; i < n; i++) line[i] = bladeTenToEight(s[x + i]);
				bladeScreenStore(to + y * to_row + x * 4, line, n * 4);
			}
		}
		__asm__ volatile("sfence" ::: "memory");
	}
	if (!direct) fAccel->fOutside[fNumber].end(fNumber, true);
	const uint64_t now = mach_absolute_time();
	uint64_t ns = 0, since = 0, between = 0;
	absolutetime_to_nanoseconds(now - start, &ns);
	absolutetime_to_nanoseconds(now - told, &since);
	if (last) absolutetime_to_nanoseconds(now - last, &between);
	last = now;
	took += ns;
	if (ns > most) most = ns;
	if (between > gap) gap = between;
	fFrames++;
	shown++;
	if (!told || since > 5000000000ULL) {
		IOLog("blade-outside: screen %u: %u pictures shown in %llu ms, %llu us each, at most %llu us, longest wait %llu ms, format %#x, %s\n", fNumber + 1, shown,
		    (unsigned long long)(told ? since / 1000000 : 0), (unsigned long long)(took / shown / 1000), (unsigned long long)(most / 1000), (unsigned long long)(gap / 1000000), format, direct ? "without a copy" : "copied");
		shown = 0;
		took = most = gap = 0;
		told = now;
	}
}

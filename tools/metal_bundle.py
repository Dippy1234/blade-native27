"""Metal for the Blade: the kernel service (metal/kext) and the plugin bundle it names, BladeMetal.bundle.

The plugin is the owner's XnuCpuMetal (xnulinux, read only) with the names below changed, so that it opens Mesa's Intel
driver on BladeGPU. The installed XnuCpuMetal.bundle is not touched. private/metal holds its two libraries, pinned.
"""
import hashlib,os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

HOSTED=Path.home()/'xnulinux'
SOURCE=HOSTED/'gpu/xnu-cpu-metal/src/xnu-cpu-metal-bundle'
CXX=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang++'
SDK=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk'
BUNDLE='/Library/GPUBundles/BladeMetal.bundle/Contents'
LIBRARIES={'libxnu_m2v.dylib':'d5504781b28c8d7a','libvulkan.1.dylib':'244e2bc9878df655'}
PLUGIN=(('/Frameworks/libvulkan_virtio.dylib','/Frameworks/libvulkan_intel.dylib',1),
        ('IOServiceMatching("XnuDrm")','IOServiceMatching("BladeGPU")',1),
        ('IOServiceMatching("XnuCpuMetalAccelerator")','IOServiceMatching("BladeMetalAccelerator")',3))
# CoreDisplay (26B131) keeps "this colour step is done by the GPU" from one picture to the next: after one picture that fell
# back, all the later ones get an extra pass over the whole screen, until the screen's colour space changes. WindowServer
# logs that state (blade-pipe:), and gives the steps back to the display as CoreDisplay itself does after such a change
# (UpdateTargetStateColorProcessing). Its own check of what the display can do then decides again, so a real need for the
# pass stays. At most 12 times, a second apart. blade-pass=0 (boot-arg): only log. Any other CoreDisplay: nothing.
PLUGIN+=(('static void xcmScreenSend(',r"""static bool bladeRead(uint64_t from, void *to, size_t size) {
    mach_vm_size_t got = 0;
    return from > 0x100000000ull && !(from & 3) && mach_vm_read_overwrite(mach_task_self(), from, size, (mach_vm_address_t)to, &got) == KERN_SUCCESS && got == size;
}
static void bladePipeLook() {
    static const uint64_t kImage = 0x7ff8078a0000, kCommit = 0x7ff807963ea8, kCommitEnd = kCommit + 15972;
    static const uint64_t kPass = 0x7ff80795e542, kPassReturn = 0x7ff8079637be;        // RunFullDisplayPipe, its call in RunGPUDisplayPipe
    static uint64_t slide = 0, pipe = 0;
    static pthread_t thread;
    static unsigned said = 0, passes = 0, pictures = 0, lists = 0;
    static uint32_t before[40];
    if (!xcmIsWindowServer()) return;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        for (uint32_t i = 0; i < _dyld_image_count(); i++) {
            const char *name = _dyld_get_image_name(i);
            const size_t size = name ? strlen(name) : 0;
            if (size < 12 || strcmp(name + size - 12, "/CoreDisplay")) continue;
            const uint64_t by = (uint64_t)_dyld_get_image_header(i) - kImage;
            uint8_t call[5] = {};
            int32_t to = 0;
            memcpy(call, (const void *)(kPassReturn + by - 5), 5);
            memcpy(&to, call + 1, 4);
            if (call[0] == 0xe8 && kPassReturn + to == kPass) slide = by;
        }
        fprintf(stderr, "blade-pipe: CoreDisplay %s\\n", slide ? "known" : "not the one it knows");
    });
    if (!slide) return;
    if (++lists % 500 == 0 && lists <= 20000) fprintf(stderr, "blade-pipe: %u command lists, %u passes\\n", lists, passes);
    const uint64_t top = (uint64_t)pthread_get_stackaddr_np(pthread_self()), bottom = top - pthread_get_stacksize_np(pthread_self());
    uint64_t frame = (uint64_t)__builtin_frame_address(0), found = 0;
    bool inside = false;
    for (int i = 0; i < 40 && frame > bottom && frame + 16 <= top && !(frame & 7); i++) {
        const uint64_t next = ((uint64_t *)frame)[0], back = ((uint64_t *)frame)[1] - slide;
        if (back == kPassReturn) found = ((uint64_t *)frame)[-2];       // RunGPUDisplayPipe's r14: the DisplayPipe
        if (back >= kCommit && back < kCommitEnd) inside = true;
        if (next <= frame) break;
        frame = next;
    }
    if (found) {
        if (pipe && pipe != found) return;
        pipe = found;
        thread = pthread_self();
        passes++;
    } else if (!pipe || inside || !pthread_equal(thread, pthread_self())) return;
    else pictures++;
    uint64_t wanted = 0, shown = 0;
    uint32_t now[40] = {};
    if (!bladeRead(pipe + 0x738, &wanted, 8) || !bladeRead(pipe + 0x610, &shown, 8) || !bladeRead(wanted, now, 0x60) || !bladeRead(shown + 0x28, now + 24, 0x38) ||
        !bladeRead(pipe + 0x2b0, now + 38, 4) || !bladeRead(pipe + 0x914, now + 39, 4)) return;
    uint8_t forced[2] = {};
    forced[0] = *(const uint8_t *)(pipe + 0x290);
    forced[1] = *(const uint8_t *)(pipe + 0x940);
    if (found && said < 60 && memcmp(before, now, sizeof(now))) {
        memcpy(before, now, sizeof(now));
        said++;
        fprintf(stderr, "blade-pipe: pass %u, other lists %u, mode %u, reasons %#x, forced %u %u, first %u %u %u, steps %u/%x %u/%x %u/%x %u/%x %u/%x, shown %u/%x %u/%x %u/%x %u/%x %u/%x\\n",
                passes, pictures, now[38], now[39], forced[0], forced[1], now[1], now[4], now[7], now[10], now[11], now[13], now[14], now[16], now[17], now[19], now[20], now[22], now[23],
                now[24], now[25], now[27], now[28], now[30], now[31], now[33], now[34], now[36], now[37]);
        uint64_t at = 0, plane[6] = {};                                 // what CoreDisplay kept of the screen's description
        uint32_t flags[3] = {};
        if (bladeRead(pipe + 0x68, &at, 8) && bladeRead(at + 0xb0, &at, 8) && bladeRead(at + 0x90, &at, 8) && bladeRead(at + 0x78, plane, sizeof(plane)))
            for (int i = 0; i < 3; i++) if (plane[2 * i]) bladeRead(plane[2 * i + 1], flags + i, 4);
        fprintf(stderr, "blade-pipe: entries linearization %llu/%x, gamma %llu/%x, matrix %llu/%x\\n", plane[0], flags[0], plane[2], flags[1], plane[4], flags[2]);
    }
}
static void xcmScreenSend(""".replace('\\\\n','\\n'),1),
    ('    [self _writeTwinsBack];\n    if (_handle) {','    [self _writeTwinsBack];\n    bladePipeLook();\n    if (_handle) {',1))
KEXTS=HOSTED/'x86/kexts'
# The hosted accelerator, its display pipe and its screen, for a screen in the graphics chip's own memory: mapped
# write-combined, exactly as large as it is (no second picture and no header of Linux's behind it), at 60 Hz for now.
ACCELERATOR=(('XnuCpuMetalAccelerator','BladeMetalAccelerator',18),
    ('"XnuCpuMetal"','"BladeMetal"',1),
    ('"XnuCpuMetal (lavapipe)"','"Intel UHD Graphics"',1),
    ('kDefaultRefreshHz = 144','kDefaultRefreshHz = 240',1),
    ('const IOByteCount totalBytes = 2ULL * slot + 4096ULL;','const IOByteCount totalBytes = fbBytes;',1),
    ('kIOMapAnywhere | kIOMapCopybackInnerCache','kIOMapAnywhere | kIOMapWriteCombineCache',2),
    ("""				volatile XnuFbHdr *hdr = (volatile XnuFbHdr *)(fScanout + 2ULL * slot);
				if (hdr->magic == kXnuFbMagic && hdr->version == 1 && hdr->slotStride == slot) {
					fFbHdr = hdr;
					fFbSlotStride = slot;
				}
""",'',1),
    ('		const IOByteCount slot = (fbBytes + 4095ULL) & ~4095ULL;\n','',1),
    ('#include <string.h>\n','#include <string.h>\n#include "blade_log.h"\n\nvoid (*bladeSay)(const char *, ...);\n',1),
    ('	const char *pname = provider ? provider->getName() : nullptr;\n',"""	const char *pname = provider ? provider->getName() : nullptr;
	if (OSData *say = OSDynamicCast(OSData, provider->getProperty("BladeSay"))) {
		if (say->getLength() == sizeof(bladeSay)) memcpy(&bladeSay, say->getBytesNoCopy(), sizeof(bladeSay));
		provider->removeProperty("BladeSay");
	}
	if (OSData *flip = provider ? OSDynamicCast(OSData, provider->getProperty("BladeFlip")) : nullptr) {
		if (flip->getLength() == sizeof(bladeFlip)) memcpy(&bladeFlip, flip->getBytesNoCopy(), sizeof(bladeFlip));
		provider->removeProperty("BladeFlip");
	}
""",1))
# Linearization is for plane 0 (+4, which was missing: IOPresentment dropped the entry, CoreDisplay saw no linearization at
# all) and can change between two pictures (flag 4), as the matrix and the gamma table already say. Without both
# CoreDisplay colours one picture with the GPU instead, and that state then keeps itself: each picture got an extra pass
# over the whole screen, a table made anew under a lock, and a wait. blade-color=0: as before. The tables that now come
# here instead are NOT applied yet, only logged (raw float bits): the pipe's own colour hardware is the next step.
ACCELERATOR+=(('				put32(0x000, 0x00100000); put32(0x00c, 0x41855555);\n',"""				uint32_t colour = 1;
				PE_parse_boot_argn("blade-color", &colour, sizeof(colour));
				put32(0x000, colour ? 0x00100004 : 0x00100000); put32(0x00c, 0x41855555);
				if (colour) put32(0x004, 1); // for plane 0: without it IOPresentment drops the whole entry
""",1),
    ('	case 11: // transaction_set_pipe_postcscgamma_vid\n		ret = kIOReturnSuccess;\n',"""	case 11: // transaction_set_pipe_postcscgamma_vid
		bladeTable(selector, args);
		ret = kIOReturnSuccess;
""",1),
    ('IOReturn XnuDisplayPipeUserClient::doTransactionEnd(',"""// What the display hardware is asked to do to the colours: each different table once.
static void bladeColour(const char *what, uint32_t selector, const uint32_t *words, uint32_t count, uint64_t size)
{
	static uint32_t seen[24];
	static uint32_t known;
	uint32_t sum = 2166136261u ^ selector;
	for (uint32_t i = 0; i < count; i++) sum = (sum ^ words[i]) * 16777619u;
	for (uint32_t i = 0; i < known; i++) if (seen[i] == sum) return;
	if (known == 24) return;
	seen[known++] = sum;
	IOLog("blade-color: %s %u, %llu bytes\\n", what, selector, (unsigned long long)size);
	for (uint32_t i = 0; i + 8 <= count; i += 8)
		IOLog("blade-color:  %08x %08x %08x %08x %08x %08x %08x %08x\\n", words[i], words[i + 1], words[i + 2], words[i + 3],
		    words[i + 4], words[i + 5], words[i + 6], words[i + 7]);
}

static void bladeTable(uint32_t selector, IOExternalMethodArguments *args)
{
	uint32_t words[16 + 4 * 16] = {};       // the head, then 16 places spread over the rest
	const uint64_t size = args->structureInputDescriptor ? args->structureInputDescriptor->getLength() : args->structureInputSize;
	IOMemoryDescriptor *from = args->structureInputDescriptor;
	if (size < 64 || size > 0x300000 || (!from && !args->structureInput)) return;
	if (from && from->prepare(kIODirectionOut) != kIOReturnSuccess) return;
	for (uint32_t i = 0; i < 17; i++) {
		const uint64_t at = i == 0 ? 0 : (64 + (size - 64 - 16) * (i - 1) / 15) & ~3ULL;
		const uint32_t bytes = i == 0 ? 64 : 16;
		uint32_t *const to = i == 0 ? words : words + 16 + 4 * (i - 1);
		if (at + bytes > size) continue;
		if (from) from->readBytes(at, to, bytes);
		else memcpy(to, (const uint8_t *)args->structureInput + at, bytes);
	}
	if (from) from->complete(kIODirectionOut);
	words[0] = 0;                           // the transaction's number
	bladeColour("table", selector, words, sizeof(words) / 4, size);
}

IOReturn XnuDisplayPipeUserClient::doTransactionEnd(""",1),
    ('	if ((dirtyMask & 1ULL) && planeType == 1 && surfaceID != 0) {\n',"""	if (dirtyMask & 0x40ULL) {              // the colour matrix
		uint32_t matrix[24] = {};
		memcpy(matrix, in + 0xb0, 0x48);
		bladeColour("matrix", 64, matrix, 24, 0x48);
	}
	if ((dirtyMask & 1ULL) && planeType == 1 && surfaceID != 0) {
""",1))
# Pictures are drawn out of sight (rootprobe/flip.inc), and the log says how long WindowServer itself takes for one.
ACCELERATOR+=(('void (*bladeSay)(const char *, ...);\n','void (*bladeSay)(const char *, ...);\nstatic struct { uint8_t *(*next)(void); void (*show)(void); void (*shown)(void); } bladeFlip;\n',1),
    ('	uint8_t *dstBase = fFbHdr ? (fScanout + (size_t)nextSlot * fFbSlotStride) : fScanout;\n',"""	uint8_t *const hidden = bladeFlip.next && fVideo.v_rowBytes == fVideo.v_width * 4 ? bladeFlip.next() : nullptr;   // the kernel checked the chip's screen is this one
	uint8_t *dstBase = hidden ? hidden : fScanout;
""",1),
    ('	if (fFbHdr) {\n		__atomic_store_n(&fFbHdr->activeW',"""	if (hidden) bladeFlip.show();
	if (bladeFlip.shown) bladeFlip.shown();
	if (fFbHdr) {
		__atomic_store_n(&fFbHdr->activeW""",1),
    ('	uint32_t fNotDrawn = 0;\n','	uint32_t fNotDrawn = 0;\n	uint64_t fToldAt = 0, fMakingNs = 0, fMakingMaxNs = 0;       // from "the last one is shown" to the next picture\n	uint32_t fMade = 0;\n',1),
    ('	fShownCount -= n;\n','	if (n) fToldAt = now;\n	fShownCount -= n;\n',1),
    ('		fSwaps[fSwapCount++] = { surfaceID, fCurrentTxID, txBlock };\n',"""		fSwaps[fSwapCount++] = { surfaceID, fCurrentTxID, txBlock };
		if (surfaceID && fToldAt) {
			uint64_t making = 0;
			absolutetime_to_nanoseconds(mach_absolute_time() - fToldAt, &making);
			fToldAt = 0;
			if (making < 250000000ULL) {
				fMade++;
				fMakingNs += making;
				if (making > fMakingMaxNs) fMakingMaxNs = making;
			}
		}
""",1),
    ('		fSameAgain = 0;\n',"""		IOLog("xnudisplaypipe: from one shown to the next handed in: %u times, avg %llu us, max %llu us\\n", fMade,
		    (unsigned long long)(fMade ? fMakingNs / fMade / 1000ULL : 0), (unsigned long long)(fMakingMaxNs / 1000ULL));
		fMade = 0;
		fMakingNs = fMakingMaxNs = 0;
		fSameAgain = 0;
""",1))
PANEL=(('XnuCpuMetalAccelerator','BladeMetalAccelerator',4),
    ('kDefaultRefreshHz = 144','kDefaultRefreshHz = 240',1),
    ('extern "C" long xnulinux_chan_control(int op, unsigned int channel);\n',
     '// No Linux here, so no channel to it: no backlight control yet, and the one size of the screen.\nstatic long xnulinux_chan_control(int, unsigned int) { return -2; }\n',1),
    ('extern "C" long xnulinux_chan_write(unsigned int channel, const void *bytes, unsigned long length);\n',
     'static long xnulinux_chan_write(unsigned int, const void *, unsigned long) { return -2; }\n',1),
    ('fromPath("/chosen/xnulinux-gpu", gIODTPlane)','fromPath("/chosen", gIODTPlane)',1),
    ('kFramebufferSupportsCopybackCache','0',1),
    ('#include <pexpert/pexpert.h>\n','#include <pexpert/pexpert.h>\n#include "blade_log.h"\n',1),
    ("""extern "C" {
kern_return_t native_kext_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
kern_return_t native_kext_stop(kmod_info_t *, void *) { return KERN_SUCCESS; }
}""",'',1))
# The pointer: the kernel's rootprobe/pointer.inc shows it on the chip's own plane; IOFramebuffer turns macOS's picture into pixels.
PANEL+=(('	IOWorkLoop *fVBLWorkLoop = nullptr;\n','	void flushCursor() override;\n	IOReturn setCursorImage(void *image) override;\n	IOReturn setCursorState(SInt32 x, SInt32 y, bool visible) override;\n	struct { bool (*picture)(const uint32_t *, uint32_t, uint32_t); void (*place)(int32_t, int32_t, bool); } fPointer = {};\n	uint32_t *fPointerPixels = nullptr;\n	uint32_t fPointerDrawn = 0, fPointerMoved = 0, fPointerPictures = 0, fPointerRefused = 0;\n	uint64_t fPointerTold = 0;\n	IOWorkLoop *fVBLWorkLoop = nullptr;\n',1),
    ('	OSSafeReleaseNULL(light);\n	return IOFramebuffer::start(provider);\n',"""	OSSafeReleaseNULL(light);
	if (OSData *calls = provider ? OSDynamicCast(OSData, provider->getProperty("BladePointer")) : nullptr) {
		fPointerPixels = calls->getLength() == sizeof(fPointer) ? (uint32_t *)IOMallocData(256 * 256 * 4) : nullptr;
		if (fPointerPixels) memcpy(&fPointer, calls->getBytesNoCopy(), sizeof(fPointer));
		provider->removeProperty("BladePointer");
	}
	IOLog("XnuDisplay: pointer drawn by %s\\n", fPointerPixels ? "the screen's chip" : "WindowServer");
	return IOFramebuffer::start(provider);
""",1),
    ('	case kIOHardwareCursorAttribute:\n		*value = 0;\n','	case kIOHardwareCursorAttribute:\n		*value = fPointerPixels ? 1 : 0;\n',1),
    ('OSDefineMetaClassAndStructors(XnuAppleIntelFramebuffer, IOFramebuffer)\n',"""OSDefineMetaClassAndStructors(XnuAppleIntelFramebuffer, IOFramebuffer)

// IOFramebuffer calls this after it has drawn or removed a pointer in the picture itself.
void XnuAppleIntelFramebuffer::flushCursor()
{
	fPointerDrawn++;
	IOFramebuffer::flushCursor();
}

IOReturn XnuAppleIntelFramebuffer::setCursorImage(void *image)
{
	if (!fPointerPixels) return kIOReturnUnsupported;
	IOHardwareCursorDescriptor kind = {};
	kind.majorVersion = kHardwareCursorDescriptorMajorVersion;
	kind.minorVersion = kHardwareCursorDescriptorMinorVersion;
	kind.width = kind.height = 256;
	kind.bitDepth = 32;
	IOHardwareCursorInfo made = {};
	made.majorVersion = kHardwareCursorInfoMajorVersion;
	made.minorVersion = kHardwareCursorInfoMinorVersion;
	made.hardwareCursorData = (UInt8 *)fPointerPixels;
	const bool good = convertCursorImage(image, &kind, &made) && fPointer.picture(fPointerPixels, made.cursorWidth, made.cursorHeight);
	if (good ? fPointerPictures++ < 3 : fPointerRefused++ < 3)
		IOLog("XnuDisplay: pointer picture %ux%u %s\\n", made.cursorWidth, made.cursorHeight, good ? "shown" : "REFUSED");
	return good ? kIOReturnSuccess : kIOReturnUnsupported;
}

IOReturn XnuAppleIntelFramebuffer::setCursorState(SInt32 x, SInt32 y, bool visible)
{
	if (!fPointerPixels) return kIOReturnUnsupported;
	fPointer.place(x, y, visible);
	uint64_t now = 0;
	absolutetime_to_nanoseconds(mach_absolute_time(), &now);
	fPointerMoved++;
	if (now - fPointerTold > 5000000000ULL) {
		fPointerTold = now;
		IOLog("XnuDisplay: pointer placed %u times, %u pictures, %u refused, drawn into the desktop %u times\\n", fPointerMoved,
		    fPointerPictures, fPointerRefused, fPointerDrawn);
	}
	return kIOReturnSuccess;
}
""",1))
SURFACES=(('#include "XnuIntelSurfaceClient.h"\n','#include "XnuIntelSurfaceClient.h"\n#include <IOKit/IOLib.h>\n#include "blade_log.h"\n',1),)
INFO=(('<string>org.xnulinux.XnuCpuMetal</string>','<string>local.blade.BladeMetal</string>',1),
      ('<string>XnuCpuMetal</string>','<string>BladeMetal</string>',2))

def changed(path,pairs):
    text=path.read_text()
    for old,new,count in pairs:
        require(text.count(old)==count)
        text=text.replace(old,new)
    return text

def library(name):
    data=(Path('private/metal')/name).read_bytes()
    require(hashlib.sha256(data).hexdigest().startswith(LIBRARIES[name]))
    return data

def start_plugin(folder):
    """Starts the compiler; returns its process."""
    source=folder/'XnuCpuMetalPlugin.mm'
    source.write_text(changed(SOURCE/source.name,PLUGIN))
    return subprocess.Popen([CXX,'-O2','-std=c++20','-fobjc-arc','-w',f'-I{SOURCE}','-bundle','-o',folder/'BladeMetal',source,
        'private/metal/libxnu_m2v.dylib','-Wl,-rpath,@loader_path/../Frameworks',f'-F{SDK}/System/Library/PrivateFrameworks',
        *(x for f in ('Foundation','Metal','IOKit','IOSurface','IOGPU') for x in ('-framework',f))])

def start_check(folder):
    return subprocess.Popen([CXX,'-O2','-std=c++20','-fobjc-arc','-Wall','-Wextra','-Werror','-o',folder/'metal-check','metal/metal_check.mm',
        *(x for f in ('Foundation','Metal','IOKit','IOSurface') for x in ('-framework',f))])

def info():
    text=changed(SOURCE/'Info.plist',INFO)
    require(plistlib.loads(text.encode())['CFBundleExecutable']=='BladeMetal')
    return text.encode()

# The Surface Laptop Studio (root_mount --surface): its Iris Xe by name, and its 120 Hz panel (2400x1600) instead of the
# Blade's 240 Hz one.
def for_surface(patches):
    swap={'"Intel UHD Graphics"':'"Intel Iris Xe Graphics"','kDefaultRefreshHz = 240':'kDefaultRefreshHz = 120'}
    out=tuple((old,swap.get(new,new),n) for old,new,n in patches)
    require(sum(a!=b for a,b in zip(patches,out))==(2 if patches is ACCELERATOR else 1))
    return out

def kext(folder,surface=False):
    """Builds the kernel service; returns its row for collection_probe.build(own=...)."""
    source=folder/'BladeMetal.source'
    shutil.copytree('metal/kext',source)
    accelerator,panel=(for_surface(ACCELERATOR),for_surface(PANEL)) if surface else (ACCELERATOR,PANEL)
    (source/'BladeMetal.cpp').write_text(changed(KEXTS/'XnuCpuMetal/XnuCpuMetal.cpp',accelerator))
    (source/'BladePanel.cpp').write_text(changed(KEXTS/'XnuDisplay/XnuDisplay.cpp',panel))
    (source/'BladeSurfaces.cpp').write_text(changed(KEXTS/'XnuCpuMetal/XnuIntelSurfaceClient.cpp',SURFACES))
    shutil.copyfile(KEXTS/'XnuCpuMetal/XnuIntelSurfaceClient.h',source/'XnuIntelSurfaceClient.h')
    env=dict(os.environ,LLVM21_BIN='/usr/bin',DVM=str(Path.home()/'w/dvm'))
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,env=env)
    bundle=folder/'BladeMetal.kext'
    about=plistlib.loads((bundle/'Contents/Info.plist').read_bytes())
    data=inspect(str(bundle/'Contents/MacOS/BladeMetal'))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,about['CFBundleIdentifier'],dict(path='BladeMetal.kext/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

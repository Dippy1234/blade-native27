// SPDX-License-Identifier: GPL-2.0-only
// BladeCamera: tells macOS which of its programs drives the Surface's front camera, an ordinary USB (UVC) camera.
// Apple's UVCAssistant only looks at USB interfaces that carry the property CameraAssistantBundleID. On a Mac Apple's own
// UVCService puts it there during its probe and then steps back; our kernel has no UVCService. This does the same for the
// colour camera. The infrared one (interfaces 2 and 3) is left alone. Boot argument blade-camera=0: it stays away.
#include <TargetConditionals.h>
#undef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <pexpert/pexpert.h>

class BladeCamera : public IOService {
	OSDeclareDefaultStructors(BladeCamera)
public:
	IOService *probe(IOService *provider, SInt32 *score) override;
};

OSDefineMetaClassAndStructors(BladeCamera, IOService);

IOService *
BladeCamera::probe(IOService *provider, SInt32 *)
{
	int on = 1;
	PE_parse_boot_argn("blade-camera", &on, sizeof(on));
	OSNumber *number = OSDynamicCast(OSNumber, provider->getProperty("bInterfaceNumber"));
	OSDictionary *labels = OSDynamicCast(OSDictionary, getProperty("BladeCameraLabels"));
	if (!on || number == nullptr || number->unsigned32BitValue() > 1 || labels == nullptr ||
	    provider->getProperty("CameraAssistantBundleID") != nullptr) {
		return nullptr;
	}
	OSCollectionIterator *each = OSCollectionIterator::withCollection(labels);
	if (each != nullptr) {
		while (OSObject *next = each->getNextObject()) {
			const OSSymbol *key = OSDynamicCast(OSSymbol, next);
			if (key != nullptr) {
				provider->setProperty(key, labels->getObject(key));
			}
		}
		each->release();
		IOLog("blade-camera: interface %u given to macOS's camera program\n", number->unsigned32BitValue());
	}
	return nullptr;         // nothing to drive: the camera stays free for Apple's program
}

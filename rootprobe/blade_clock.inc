// Read-only wall clock for firmware that hides its ACPI RTC device (the Blade
// exposes only AWAC). Apple's ACPI expert waits for an IORTC without a timeout.
// Only the CMOS index port is written; no CMOS data register ever is.
#include <IOKit/rtc/IORTCController.h>

class BladeRTC : public IORTC
{
	OSDeclareDefaultStructors(BladeRTC);
public:
	virtual long getGMTTimeOfDay( void ) APPLE_KEXT_OVERRIDE;
	virtual void setGMTTimeOfDay( long secs ) APPLE_KEXT_OVERRIDE { (void) secs; }
	virtual void setAlarmEnable( IOOptionBits message ) APPLE_KEXT_OVERRIDE { (void) message; }
};

OSDefineMetaClassAndStructors(BladeRTC, IORTC);

static uint8_t
blade_cmos(uint8_t index)
{
	uint8_t value;
	__asm__ volatile ("outb %0, $0x70" : : "a" (index));
	__asm__ volatile ("inb $0x71, %0" : "=a" (value));
	return value;
}

#include "cmos_time.h"

long
BladeRTC::getGMTTimeOfDay( void )
{
	uint8_t now[7], again[7];
	for (unsigned attempt = 0; attempt < 1000; attempt++) {
		if (!(blade_cmos(0x0a) & 0x80)) {
			boolean_t enabled = ml_set_interrupts_enabled(FALSE);
			blade_cmos_read(now, blade_cmos);
			blade_cmos_read(again, blade_cmos);
			ml_set_interrupts_enabled(enabled);
			if (!memcmp(now, again, sizeof(now))) {
				return (long) blade_cmos_seconds(now);
			}
		}
		IODelay(100);
	}
	return 0;
}

static void
blade_publish_clock(IOService *parent)
{
	BladeRTC * clock = new BladeRTC;
	if (!clock || !clock->init() || !clock->attach(parent)) {
		panic("Blade Native 27: no clock");
	}
	clock->registerService();
	IOService::publishResource("IORTC", clock);
	IOLog("Blade Native 27: read-only CMOS clock, %ld\n", clock->getGMTTimeOfDay());
	clock->release();
}

// The chip starts with the first listed program that opens (the driver's start 2; only with blade-nv-auto=1, else it wants the administrator and nothing
// happens). Another program may be starting it at this moment: then wait for that. True when the chip runs. The mark is NVRMDisplay: made at the end of a start.
#pragma once
#include <IOKit/IOKitLib.h>
#include <unistd.h>
static bool blade_nvidia_runs(void)
{
	io_service_t mark = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("NVRMDisplay"));
	if (mark) IOObjectRelease(mark);
	return mark != 0;
}
static bool blade_start_nvidia(void)
{
	if (blade_nvidia_runs()) return true;
	io_service_t driver = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("NVRM"));
	io_connect_t c = 0;
	if (!driver) return false;               // the chip is off in the BIOS
	kern_return_t r = IOServiceOpen(driver, mach_task_self(), 0, &c);
	IOObjectRelease(driver);
	if (r) return false;
	const uint64_t whole = 2;
	for (int tries = 0; tries < 300; tries++) {              // 30 seconds at most, and only while another program is starting it
		r = IOConnectCallScalarMethod(c, 0, &whole, 1, nullptr, nullptr);
		if (r != kIOReturnBusy) break;
		usleep(100000);
	}
	IOServiceClose(c);
	return !r && blade_nvidia_runs();
}

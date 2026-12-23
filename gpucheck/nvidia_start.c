// Asks the NVIDIA driver (NVRM) for one of its two start steps: nvidia_start 1 | 2 . For the administrator; the driver refuses others.
// 1: NVIDIA's resource manager in the kernel, the chip untouched. 2: the chip starts (GSP firmware from /Library/NullMoth/nvfw).
#include <IOKit/IOKitLib.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdlib.h>
int main(int n, char **v)
{
	const uint64_t step = n == 2 ? strtoull(v[1], NULL, 10) : 0;
	if (step < 1 || step > 2) { puts("nvidia_start 1 or 2"); return 2; }
	io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("NVRM"));
	if (!s) { puts("the driver is not there (chip off in the BIOS, or another kernel)"); return 3; }
	io_connect_t c = 0;
	kern_return_t r = IOServiceOpen(s, mach_task_self(), 0, &c);
	if (r) { printf("the driver does not open: %#x\n", r); return 4; }
	mach_timebase_info_data_t t;
	mach_timebase_info(&t);
	const uint64_t from = mach_absolute_time();
	r = IOConnectCallScalarMethod(c, 0, &step, 1, NULL, NULL);
	printf("step %llu: %s (%#x) after %llu ms\n", step, r ? "FAILED" : "done", r, (mach_absolute_time() - from) * t.numer / t.denom / 1000000);
	IOServiceClose(c);
	return r ? 1 : 0;
}

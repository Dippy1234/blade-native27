#include <stdio.h>
#include "../battery/kext/battery_math.h"
int main() {
	unsigned a[11];
	for (;;) {
		for (unsigned &x : a) {
			if (scanf("%u", &x) != 1) {
				printf("%u %u %u %u\n", batterySmooth(0, 1000, true), batterySmooth(1000, 2000, true),
				    batterySmooth(1000, 2000, false), batterySmooth(1000, kBatteryUnknown, true));
				return 0;
			}
		}
		BatteryDetails d = {};
		d.unit = a[0], d.designCapacity = a[1], d.fullCapacity = a[2], d.designVoltage = a[3], d.cycles = a[4];
		const BatteryNow n = { a[5], a[6], a[7], a[8] };
		const BatteryView v = batteryView(d, n, a[9], a[10]);
		printf("%d %d %d %d %u %u %u %u %u %u %d %d\n", v.ok, v.external, v.charging, v.full, v.percent, v.voltage, v.remaining,
		    v.capacity, v.design, v.cycles, v.amperage, v.minutes);
	}
}

// Which way macOS's disk service opens FAT and exFAT disks, as macOS itself answers (tools/usb_disks.sh). 1 = through FSKit, 0 = the kernel's own driver.
#include <stdbool.h>
#include <stdio.h>
extern bool _os_feature_enabled_impl(const char *domain, const char *name);
int main(void) { printf("%d%d\n", _os_feature_enabled_impl("DiskArbitration", "FSKitModulesProbe"), _os_feature_enabled_impl("FSKit", "msdosUseFSKitModule")); return 0; }

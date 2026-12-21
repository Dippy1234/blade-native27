#!/bin/bash
# Surface hardware survey for Blade Native 27, run in macOS 26 on the Surface: READ ONLY. It changes nothing, installs nothing,
# needs no password and sends nothing anywhere. It writes surface-survey.txt on the Desktop.
# Serial numbers, hardware UUIDs, MAC addresses, user and network names are left out.
#   bash surface_survey_mac.sh
out="$HOME/Desktop/surface-survey.txt"
hide() { sed -E -e 's/([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}/(mac hidden)/g' \
    -e '/[Ss]erial|UUID|Provisioning UDID|SSID|Network Name|User Name|Computer Name/d'; }
part() { printf '\n== %s\n' "$1"; }
{
part 'macOS'
sw_vers
uname -v
part 'Machine (as macOS sees it)'
system_profiler SPHardwareDataType 2>/dev/null | hide
sysctl -n machdep.cpu.brand_string hw.memsize hw.physicalcpu hw.logicalcpu machdep.cpu.family machdep.cpu.model 2>/dev/null
part 'Start-up: OpenCore and settings'
nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null | cut -f2
echo "boot-args: $(sysctl -n kern.bootargs)"
csrutil status 2>/dev/null
part 'Kexts loaded that are not Apple'"'"'s'
kmutil showloaded --list-only 2>/dev/null | grep -v 'com\.apple\.' || kextstat 2>/dev/null | grep -v 'com\.apple\.'
part 'Graphics'
system_profiler SPDisplaysDataType 2>/dev/null | hide
part 'PCI devices'
system_profiler SPPCIDataType 2>/dev/null | hide
ioreg -r -c IOPCIDevice -d 1 -k vendor-id 2>/dev/null | grep -E '^\+-o|"(vendor-id|device-id|subsystem-id|subsystem-vendor-id|class-code)"' | hide
part 'Wi-Fi and Bluetooth hardware'
system_profiler SPAirPortDataType 2>/dev/null | grep -E 'Card Type|Firmware|Supported|Country|Status' | hide
system_profiler SPBluetoothDataType 2>/dev/null | grep -E 'Chipset|Firmware|Transport|Vendor|State' | hide
part 'Input devices (keyboard, trackpad, touch screen, pen)'
ioreg -r -c IOHIDDevice -d 1 2>/dev/null | grep -E '"(Product|Manufacturer|Transport|PrimaryUsagePage|PrimaryUsage|VendorID|ProductID)"' | hide
ioreg -l -w0 2>/dev/null | grep -oE '(MSHW|MSHW[0-9]+|SAM|Surface[A-Za-z]*|VoodooI2C[A-Za-z]*|BigSurface[A-Za-z]*|ELAN[0-9A-Z]*|SYNA[0-9A-Z]*)' | sort | uniq -c
part 'USB'
system_profiler SPUSBDataType 2>/dev/null | grep -vE 'Serial|Location ID' | hide
part 'Disks'
diskutil list 2>/dev/null
diskutil apfs list 2>/dev/null | grep -E 'Container|Volume disk|Name:|Role|Capacity|FileVault|Encrypted' | hide
part 'Battery and power'
pmset -g batt 2>/dev/null
} > "$out" 2>&1
echo "Done. Saved: $out"

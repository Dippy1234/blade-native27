# Blade Native 27
Apple control ac9718fb1af618d5ce8678d0dc6e8a58f252216f throughout. No physical actions approved.

## Inventory
Blade confirmed. Internal NVMe and mounted USB excluded. See private/host-*.txt and private/26B131.jsonl. First compatibility blocker is stock ARM-only launchd. Recheck via bash scan.sh and python3 tools/cache.py.

## Build
bash build-xnu.sh compiles bcopy and bzero and an isolated start probe using reference offsets. See build/xnu-*.log. Full build blocked at /usr/bin/xcrun -sdk macosx.internal -show-sdk-path. Verify this on a provisioned builder before retrying. See docs/sources.md.

## Firmware
bash efi/build.sh produced build/EFI/BOOT/BOOTX64.EFI. See build/efi.headers and build/efi.sha256. Firmware marker unobserved. No approved media or maintenance window. Next run python3 tools/pe.py build/EFI/BOOT/BOOTX64.EFI.

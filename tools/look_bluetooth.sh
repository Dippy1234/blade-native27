#!/bin/bash
# Looks how Bluetooth is doing; changes nothing. About 25 seconds.   sudo bash tools/look_bluetooth.sh     Result: build/bluetooth-look.txt
# Bluetooth addresses are left out.
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/bluetooth-look.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
hide() { sed -E 's/([0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}/(address)/g'; }
limit() { perl -e 'alarm shift; exec {$ARGV[0]} @ARGV' "$@" 2>/dev/null </dev/null; }
one() { ps -axo pid,etime,%cpu,comm | grep -E '/(bluetoothd|BlueTool|bluetoothuserd|sharingd)$'; }
{ echo "== $(date '+%F %T'), $(sysctl -n kern.bootargs | tr ' ' '\n' | grep blade-bt)"
  one; echo "== driver"; LC_ALL=C grep -a 'blade-bt' "$log" | tail -45
  echo "== programs that ended"; LC_ALL=C grep -aE 'bluetoothd|BlueTool' "$log" | grep -av blade-bt | tail -12
  echo "== as macOS sees it"; limit 15 system_profiler SPBluetoothDataType | grep -E 'State|Chipset|Vendor ID|Product ID|Transport|Firmware|Discoverable|Connected:|Not Connected:' | head -14
  sleep 8; echo "== 8 seconds later"; one; LC_ALL=C grep -a 'blade-bt: the chip is reset' "$log" | tail -2
  ls -t /Library/Logs/DiagnosticReports 2>/dev/null | grep -iE 'bluetooth|BlueTool' | head -4; } 2>&1 | hide > "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync; cat "$out"; echo "DONE, tell Claude: done"

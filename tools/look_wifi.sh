#!/bin/bash
# When Wi-Fi went down and came back since the start, and what the driver said then; changes nothing. Under a minute.
#   sudo bash tools/look_wifi.sh     Result: build/wifi-look.txt. Addresses are hidden, lines with network names are left out.
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
out=build/wifi-look.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
hide() { LC_ALL=C sed -E 's/([0-9A-Fa-f]{1,2}[:-]){5}[0-9A-Fa-f]{1,2}/(address)/g; s/([0-9]{1,3}\.){3}[0-9]{1,3}/(address)/g' | LC_ALL=C grep -aviE 'ssid|passphrase|psk|password'; }
start=$(date -r "$(sysctl -n kern.boottime | sed -E 's/.* sec = ([0-9]+).*/\1/')" '+%F %T')
{ echo "== started $start, now $(date '+%F %T'), $(sysctl -n kern.bootargs | grep -q -- -itlawdl && echo 'AirDrop driver' || echo 'older driver')"
  perl -e 'alarm 45; exec @ARGV' /usr/bin/log show --style compact --start "$start" --predicate 'process == "configd" AND eventMessage BEGINSWITH "en0 link"' 2>/dev/null </dev/null |
    grep -oE '^[-0-9]+ [0-9:]+|link (IN)?ACTIVE' | paste - - 
  echo "== driver"; LC_ALL=C grep -aiE 'itlwm|iwx|deauth|disassoc|missed beacon|firmware error|fatal' "$log" | tail -150 | cut -c1-220; } | hide > "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"
echo "Drops since the start: $(grep -c 'INACTIVE' "$out")"; echo "DONE, tell Claude: done"

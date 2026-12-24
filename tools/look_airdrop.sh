#!/bin/bash
# Looks how Wi-Fi and AirDrop are doing; changes nothing. About 25 seconds.   sudo bash tools/look_airdrop.sh     Result: build/airdrop-look.txt
# Addresses are hidden; network names are never asked for.
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
sysctl -n kern.bootargs | grep -q -- -itlawdl || { echo "STOPPED: the version without AirDrop is running. Restart first, or install the AirDrop version."; exit 1; }
inst=$(ls -dt build/main-backup-*/COMPLETE 2>/dev/null | head -1); started=$(sysctl -n kern.boottime | sed -E 's/.* sec = ([0-9]+).*/\1/')
if [ -n "$inst" ] && [ "$(stat -f %m "$inst")" -gt "$started" ]; then echo "STOPPED: a new version was installed, but the laptop has not been restarted since. Restart, then run this again."; exit 1; fi
out=build/airdrop-look.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
hide() { sed -E 's/([0-9A-Fa-f]{1,2}[:-]){5}[0-9A-Fa-f]{1,2}/(address)/g; s/(inet6?) [^ ]+/\1 (address)/g'; }
limit() { perl -e 'alarm shift; exec {$ARGV[0]} @ARGV' "$@" 2>/dev/null </dev/null; }
one() { ps -axo pid,etime,%cpu,comm | grep -E '/(airportd|wifip2pd|sharingd|rapportd|bluetoothd|mDNSResponder)$'; }
{ echo "== $(date '+%F %T'), $(sysctl -n kern.bootargs | tr ' ' '\n' | grep -E 'itl|blade-skip' | tr '\n' ' ')"
  one
  for i in en0 awdl0 llw0; do echo "== $i"; ifconfig "$i" 2>&1 | grep -E 'flags|status|media|inet|does not exist'; done
  echo "== driver"; limit 8 ioreg -rlw0 -c AirportItlwm | grep -oE '"[A-Za-z0-9_]*(AWDL|Llw|LLW|Version)[A-Za-z0-9_]*" = [^,}]{1,80}' | grep -viE 'bssid|ssid|addr|peer|mac"' | sort -u | head -45
  LC_ALL=C grep -aiE 'itlwm|awdl|llw0' "$log" | grep -aviE 'ssid' | tail -30 | cut -c1-200
  echo "== plug-in"; LC_ALL=C grep -a "AirDrop's plug-in" "$log" | tail -2
  limit 8 lsof -p "$(pgrep -x mDNSResponder | head -1)" | grep -c awdl_d2d | sed 's/^/loaded in mDNSResponder (1 or more is good): /'
  sleep 8; echo "== 8 seconds later"; one
  echo "== announcing itself"; lsof -nP -a -c sharingd -iTCP -sTCP:LISTEN 2>/dev/null </dev/null | grep -c LISTEN | sed 's/^/doors open for the phone: /'
  limit 5 dns-sd -includeAWDL -B _airdrop._tcp local | grep -c ' Add ' | sed 's/^/AirDrop announcements heard: /'
  launchctl print "gui/${SUDO_UID:-501}/com.apple.rapportd" 2>/dev/null | grep -E '^\s*(state|runs|last exit)' 
  echo "== crash reports"; ls -t /Library/Logs/DiagnosticReports 2>/dev/null | grep -iE 'sharingd|rapportd|wifip2pd|airportd|mDNSResponder|panic' | head -6; } 2>&1 | hide > "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync; cat "$out"; echo "DONE, tell Claude: done"

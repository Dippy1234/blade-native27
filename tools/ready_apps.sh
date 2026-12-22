#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# From 27.2.1: puts the finished translations of Apple's 27.3.1 programs on the 27.3.1 data volume, with the job that translates new apps.
#   bash tools/ready_apps.sh --check    look only
#   sudo bash tools/ready_apps.sh       put them there          sudo bash tools/ready_apps.sh --undo    take them away again
# Only the "macOS 27.3.1 - Data" volume is written; macOS's own files are not changed.
set -euo pipefail
stop() { echo "STOPPED: $1"; exit 1; }
mode="${1:-}"; case "$mode" in ""|--check|--undo) ;; *) stop "unknown option $mode";; esac
root="$(cd "$(dirname "$0")/.." && pwd)"; from="$root/build/ready-26C91/aot"; mark=.blade-ready
if [ -n "${BLADE_TEST_VOLUME:-}" ]; then at="$BLADE_TEST_VOLUME"; from="$BLADE_TEST_FROM"; own=:
else
  own="chown"
  [ "$(sw_vers -buildVersion)" = 26B131 ] || stop "run it from 27.2.1"
  [ "$mode" = --check ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
  group="$(plutil -extract group raw -o - "$root/build/new-system/result.json")"; info="$(diskutil info -plist "$group")"
  [ "$(plutil -extract VolumeName raw -o - - <<<"$info")" = "macOS 27.3.1 - Data" ] || stop "the 27.3.1 volume was not found"
  disk="$(plutil -extract DeviceIdentifier raw -o - - <<<"$info")"
  place() { mount | sed -n "s|^/dev/$disk on \(.*\) (apfs.*|\1|p" | head -1; }
  at="$(place)"; [ -n "$at" ] || { [ "$mode" != --check ] && diskutil mount "$disk" >/dev/null; at="$(place)"; }
  case "$at" in /Volumes/*) ;; *) stop "the 27.3.1 volume is not open";; esac
  if mount | grep "^/dev/$disk on " | grep -q read-only; then stop "the 27.3.1 volume is open for reading only"; fi
fi
base="$at/Library/Apple/usr"; to="$base/lib/hao/aot"; support="$at/Library/Application Support/Blade"; job="$at/Library/LaunchDaemons/local.blade.translate.plist"
for d in "$base" "$at/Library/LaunchDaemons" "$at/Library/Application Support"; do [ -d "$d" ] && [ ! -L "$d" ] || stop "$d is not a folder"; done
for d in "$base/lib" "$base/lib/hao" "$to" "$support" "$job"; do [ ! -L "$d" ] || stop "$d is a link"; done
if [ "$mode" = --undo ]; then
  rm -f "$job" "$support/translate_ahead.sh"; rmdir "$support" 2>/dev/null || true
  if [ -e "$to/$mark" ]; then find "$to" -maxdepth 1 -type f \( -name '*.aot' -o -name "$mark" \) -delete; for d in "$to" "$base/lib/hao" "$base/lib"; do rmdir "$d" 2>/dev/null || true; done; fi
  sync; echo "DONE: the job and the translations are gone. 27.3.1 translates while programs run."; exit 0
fi
[ -d "$from" ] || stop "build/ready-26C91 is missing"
n="$(find "$from" -maxdepth 1 -name '*.aot' -type f | wc -l | tr -d ' ')"; [ "$n" -gt 0 ] || stop "no translations found"
need=$(( $(du -sk "$from" | cut -f1) / 1024 + 5120 )); free=$(( $(df -k "$at" | awk 'END{print $4}') / 1024 ))
[ "$free" -gt "$need" ] || stop "not enough room: $free MB free, $need MB needed"
if [ "$mode" = --check ]; then echo "READY: $n translations, $((need - 5120)) MB, for $at. Installed now: $([ -e "$job" ] && echo yes || echo no)."; exit 0; fi
echo "1. Copying $n translations ($((need - 5120)) MB)"
mkdir -p "$to"; for d in "$base/lib" "$base/lib/hao" "$to"; do $own root:wheel "$d"; chmod 755 "$d"; done; : > "$to/$mark"
find "$from" -maxdepth 1 -name '*.aot' -type f -print0 | xargs -0 -J % cp % "$to/"
for f in "$to"/*.aot; do [ -s "$f" ] && [ "$(stat -f %z "$f")" = "$(stat -f %z "$from/${f##*/}" 2>/dev/null || stat -f %z "$f")" ] || stop "a copy is damaged: ${f##*/}"; done
[ "$own" = : ] || find "$to" -maxdepth 1 -type f -print0 | xargs -0 chown root:wheel
find "$to" -maxdepth 1 -type f -print0 | xargs -0 chmod 644
echo "2. Adding the job for new apps"
mkdir -p "$support"; cp "$root/tools/translate_ahead.sh" "$support/translate_ahead.sh"; $own root:wheel "$support" "$support/translate_ahead.sh"; chmod 755 "$support" "$support/translate_ahead.sh"
cat > "$job.new" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>local.blade.translate</string>
<key>ProgramArguments</key><array><string>/bin/bash</string><string>/Library/Application Support/Blade/translate_ahead.sh</string></array>
<key>RunAtLoad</key><true/>
<key>WatchPaths</key><array><string>/Applications</string></array>
<key>ThrottleInterval</key><integer>60</integer>
<key>ProcessType</key><string>Background</string>
<key>LowPriorityIO</key><true/>
<key>Nice</key><integer>10</integer>
<key>StandardOutPath</key><string>/private/var/log/blade-translate.log</string>
<key>StandardErrorPath</key><string>/private/var/log/blade-translate.log</string>
</dict></plist>
P
plutil -lint -s "$job.new" || stop "the job file is damaged"
$own root:wheel "$job.new"; chmod 644 "$job.new"; mv "$job.new" "$job"; sync
echo "DONE: Apple's programs are translated already, and new apps will be. Undo: sudo bash tools/ready_apps.sh --undo"

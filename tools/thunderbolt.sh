#!/bin/bash
# Thunderbolt by hand. look: reads the chip's state. monitors: asks the outside monitors for their names, no picture yet. start: Apple's driver gets
# plan: says how it would light a monitor, lights nothing. light: a test picture on one monitor for 30 seconds, then everything is put back.
# screen: lights up to two monitors as screens of macOS, by hand: normally macOS's start does it. dark: off until the next restart.
# desktop: starts macOS's window program (WindowServer) anew, so that it looks for screens. It closes all apps. Logging out does not do that.
# watch: asks for 40 seconds, while the dock is plugged in again.
# direct, copy: how macOS's pictures come to the outside monitors, until the next restart: shown where they are, or copied first.
# the chip until the next restart; refused while the laptop's firmware runs the chip. All write build/thunderbolt.txt, without the devices' numbers.   sudo bash tools/thunderbolt.sh look|monitors|watch|start|plan|light|screen|desktop|dark|direct|copy
set -uo pipefail
# Does macOS's own list of graphics chips (AppleGPUWrangler) have every outside screen? Without that WindowServer never opens it.
listed() {
  local ids id list; ids="$(ioreg -w0 -rc BladeOutsideFramebuffer -d1 | sed -n 's/.*BladeOutsideFramebuffer, id \(0x[0-9a-f]*\).*/\1/p')"
  list="$(ioreg -w0 -rc AppleGPUWrangler -d1 | grep '"debug-gpus"' | grep -oE '"fbs"=\([0-9,]*\)')"
  [ -n "$ids" ] || return 1
  for id in $ids; do grep -qE "[(,]$((id))[,)]" <<< "$list" || return 1; done
}
# How many outside screens there are, and how many of them WindowServer has opened.
screens() { ioreg -w0 -rc BladeOutsideFramebuffer -d1 | grep -c '"BladeOutsideNumber"'; }
opened() { ioreg -w0 -rc BladeOutsideFramebuffer -d1 | grep -c '"IOFBDependentID"'; }
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
case "${1:-}" in look|monitors|watch|start|plan|light|screen|desktop|dark|direct|copy) ;; *) echo "STOPPED: write look, monitors, watch, plan, light, screen, desktop, dark, direct, copy or start at the end"; exit 1;; esac
root="$(cd "$(dirname "$0")/.." && pwd)"; out="$root/build/thunderbolt.txt"; tmp="$(mktemp /private/tmp/blade-tb.XXXXXX)"
if [ "$1" = watch ]; then
  echo "NOW: unplug the dock from the laptop, wait 5 seconds, plug it in again. This runs for 40 seconds..."
  end=$((SECONDS + 40)); n=0
  while [ $SECONDS -lt $end ]; do "$root/build/thunder_ask" monitors > "$tmp" || { cat "$tmp"; break; }; n=$((n + 1)); sleep 0.3; done
  echo "asked $n times" | tee "$tmp"
elif [ "$1" = light ]; then
  sync; trap '"$root/build/thunder_ask" dark >/dev/null' EXIT
  echo "A test picture (coloured bars) comes on the outside monitor for 30 seconds. Do not unplug the dock."
  if "$root/build/thunder_ask" light | tee "$tmp"; [ "${PIPESTATUS[0]}" -eq 0 ]; then sleep 30; else sleep 3; fi
  "$root/build/thunder_ask" dark | tee -a "$tmp"; trap - EXIT
elif [ "$1" = desktop ]; then
  [ "$(screens)" -gt 0 ] || { echo "STOPPED: no outside screen is lit. First: sudo bash $root/tools/thunderbolt.sh screen"; exit 1; }
  [ "$(opened)" -eq "$(screens)" ] && { echo "macOS has all outside screens already. Nothing was done."; exit 0; }
  listed || { echo "STOPPED: macOS does not count every outside screen, so this would not help. Tell Claude."; exit 1; }
  echo "This closes ALL apps without saving, and the login window comes."; printf "Is your work saved? Type yes: "; read -r answer
  [ "$answer" = yes ] || { echo "Nothing was done."; exit 0; }
  rm -f "$tmp"; sync; killall -HUP WindowServer; exit
elif [ "$1" = screen ]; then
  sync
  if "$root/build/thunder_ask" screen | tee "$tmp"; [ "${PIPESTATUS[0]}" -ne 0 ]; then echo "The monitor did not light. Nothing else was changed."
  elif sleep 2; ! listed; then echo "STOP HERE: the monitor is lit, but macOS does not count every one as a screen. Tell Claude."
  elif [ "$(opened)" -lt "$(screens)" ]; then echo "Outside monitors ready: $(screens). They are black. NOW: save your work and close your apps, then: sudo bash $root/tools/thunderbolt.sh desktop"
  else echo "The monitors should show the desktop in a few seconds."; fi
else "$root/build/thunder_ask" "$1" | tee "$tmp"; fi
[ "$1" != start ] && sleep 6 || { echo "Waiting 40 seconds for the dock..."; sleep 40; }
{ date
  echo "== the switch"; ioreg -w0 -rc BladeThunder -d1
  echo "== Apple's driver"; ioreg -w0 -l | grep -E '\+-o .*(hunderbolt|AppleHPM)' | cut -c1-170 | head -80
  echo "== devices"; ioreg -w0 -rc IOThunderboltSwitch -l | grep -E '\+-o|"(Vendor ID|Device ID|Depth|Route String|Thunderbolt Version|Device Model Name|Adapter Type|Port Number|Description|Link Width|Link Speed)' | cut -c1-170 | head -200
  echo "== the outside screen"; ioreg -w0 -rc BladeOutsideFramebuffer -d1 | grep -E '\+-o|BladeOutsideNumber|IOFBDepend|IOFBCurrentPixel|OpenGLIndex' | cut -c1-170
  ioreg -w0 -rc AppleGPUWrangler -d1 | grep debug-gpus
  echo "== PCI"; ioreg -w0 -p IODeviceTree -rn TRP0 | grep '+-o' | cut -c1-100; ioreg -w0 -p IODeviceTree -rn TRP1 | grep '+-o' | cut -c1-100
  echo "== kernel messages"; grep -aiE 'thunder|tbt|blade-monitors|blade-light|blade-outside|DMAR|VT-d fault' /private/var/db/blade-boot.log | tail -1500
} 2>&1 | sed -E 's/[0-9A-Fa-f]{8}-([0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12}/(number)/g; s/("?(UID|Serial[^"=]*|ThunderboltUUID)"? *= *).*/\1(number)/' >> "$tmp"
[ -L "$out" ] && rm "$out"; cp "$tmp" "$out"; rm "$tmp"; chown "$(stat -f %u:%g "$root/build")" "$out"
echo "DONE: tell Claude."

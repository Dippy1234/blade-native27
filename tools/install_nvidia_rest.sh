#!/bin/bash
# The NVIDIA chip goes to sleep by itself after every start of the laptop (nvidia/rest.sh). No password, nothing in the system folders.
#   bash tools/install_nvidia_rest.sh          --undo          --check          --again   (allow it again after a crash)
cd "$(dirname "$0")/.." || exit 1
H="${BLADE_TEST:-$HOME}"; at="$H/Library/Application Support/BladeNvidiaRest"; job=local.blade.nvidia-rest; plist="$H/Library/LaunchAgents/$job.plist"
stop() { echo "STOPPED: $1"; exit 1; }
[ "$(id -u)" -ne 0 ] || stop "run it without sudo"
case "${1:-}" in
--check) [ -f "$plist" ] && echo "installed" || echo "not installed"; tail -4 "$at/last.txt" 2>/dev/null; exit 0;;
--again) rm -f "$at/trying"; echo "DONE: it is tried again after the next restart."; exit 0;;
--undo) [ -n "${BLADE_TEST:-}" ] || launchctl bootout "gui/$(id -u)/$job" 2>/dev/null; rm -f "$plist" "$at/rest.sh" "$at/nvidia-start" "$at/start.out" "$at/last.txt" "$at/trying"; rmdir "$at" 2>/dev/null
  echo "DONE: removed. The NVIDIA chip stays on after a restart until something uses it."; exit 0;;
"") ;; *) stop "unknown word $1";; esac
[ -x build/nvidia-start ] || stop "build/nvidia-start is missing"
mkdir -p "$at" "$(dirname "$plist")" && cp nvidia/rest.sh "$at/rest.sh" && cp build/nvidia-start "$at/nvidia-start.new" && mv "$at/nvidia-start.new" "$at/nvidia-start" && chmod 755 "$at/rest.sh" "$at/nvidia-start" || stop "could not copy the files"
cat > "$plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>Label</key><string>$job</string><key>ProgramArguments</key><array><string>/bin/bash</string><string>$at/rest.sh</string></array>
<key>RunAtLoad</key><true/><key>ProcessType</key><string>Background</string></dict></plist>
P
plutil -lint -s "$plist" || { rm -f "$plist"; stop "the settings file is not right"; }
echo "DONE: installed. It starts working at the next restart. To undo: bash $PWD/tools/install_nvidia_rest.sh --undo"

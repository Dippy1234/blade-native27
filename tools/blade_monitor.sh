#!/bin/bash
# Builds Blade Monitor.app (apps/blade-monitor). usage: bash tools/blade_select.sh [folder to put it in, otherwise build/]
set -euo pipefail
cd "$(dirname "$0")/.."
A="build/Blade Monitor.app"; rm -rf "$A" build/blade-monitor.iconset; mkdir -p "$A/Contents/MacOS" "$A/Contents/Resources"
"$HOME/xnu86-kit/gpu-build/bin/mac-clang" -O2 -fobjc-arc -Wall -Wno-deprecated-declarations apps/blade-monitor/main.m -o "$A/Contents/MacOS/Blade Monitor" -framework Cocoa -framework IOKit -framework ServiceManagement
"$A/Contents/MacOS/Blade Monitor" --icon build/blade-monitor.iconset
/usr/bin/iconutil -c icns build/blade-monitor.iconset -o "$A/Contents/Resources/icon.icns"
cat > "$A/Contents/Info.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Blade Monitor</string><key>CFBundleIdentifier</key><string>local.blade.blade-monitor</string>
<key>CFBundleName</key><string>Blade Monitor</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleIconFile</key><string>icon</string>
<key>CFBundleShortVersionString</key><string>1.0</string><key>CFBundleVersion</key><string>1</string><key>LSMinimumSystemVersion</key><string>26.0</string>
<key>LSUIElement</key><true/><key>NSHighResolutionCapable</key><true/><key>NSPrincipalClass</key><string>NSApplication</string>
</dict></plist>
P
codesign -f -s - "$A" 2>/dev/null; codesign -v --strict "$A"
if [ -n "${1:-}" ]; then mkdir -p "$1"; [ ! -e "$1/Blade Monitor.app" ] || [ "$(/usr/bin/plutil -extract CFBundleIdentifier raw "$1/Blade Monitor.app/Contents/Info.plist")" = local.blade.blade-monitor ] || { echo "STOPPED: another app of that name is there"; exit 1; }
  rm -rf "$1/Blade Monitor.app"; cp -R "$A" "$1/"; echo "installed in $1"; fi
echo "built $A"

#!/bin/bash
# Builds build/updater/Blade Updater.app (Intel, ad-hoc signed by the linker).
set -euo pipefail
cd "$(dirname "$0")/.."
app="build/updater/Blade Updater.app/Contents"
mkdir -p "$app/MacOS"
"$HOME/xnu86-kit/gpu-build/bin/mac-clang" -x objective-c -fobjc-arc -O2 -Wall -Wextra -Wno-unused-parameter -Werror -framework AppKit updater/main.m -o "$app/MacOS/Blade Updater"
cat > "$app/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Blade Updater</string>
<key>CFBundleIdentifier</key><string>local.blade.updater</string>
<key>CFBundleName</key><string>Blade Updater</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.1</string>
<key>CFBundleVersion</key><string>1</string>
<key>LSMinimumSystemVersion</key><string>26.0</string>
<key>NSHighResolutionCapable</key><true/>
<key>BladeRoot</key><string>$PWD</string>
<key>BladePython</key><string>$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12</string>
</dict></plist>
P
plutil -lint "$app/Info.plist"
echo "Built: $PWD/build/updater/Blade Updater.app"

#!/bin/bash
# Starts one ARM app on the new translator (build/new-translator). Nothing is installed or changed; the app itself stays as it is.
# try_app.sh APP [the app's own options]     APP: a name in /Applications ("Rhino 9") or a path to a .app or program
set -euo pipefail
new="$(cd "$(dirname "$0")/.." && pwd)/build/new-translator"
[ $# -ge 1 ] || { echo "which app? for example: try_app.sh \"Rhino 9\""; exit 2; }
app="$1"; shift
for f in libhao.dylib libhao_identity.dylib; do [ -s "$new/$f" ] || { echo "STOPPED: $new/$f is missing"; exit 1; }; done
[ -e "$app" ] || app="/Applications/${app%.app}.app"
[ -e "$app" ] || { echo "STOPPED: there is no $app"; exit 1; }
if [ -d "$app" ]; then app="$app/Contents/MacOS/$(/usr/bin/plutil -extract CFBundleExecutable raw "$app/Contents/Info.plist")"; fi
if pgrep -xq "$(basename "$app" | cut -c1-15)"; then echo "STOPPED: it is open already. Quit it first."; exit 1; fi
log="$HOME/Library/Logs/blade-try-app.log"
echo "Starting. The first window can take about a minute. Leave this Terminal window open; control-C ends the app."
export DYLD_LIBRARY_PATH="$new"; exec "$app" "$@" > "$log" 2>&1

#!/bin/bash
# Rhino 9 opens by itself, hidden, after the login.   bash tools/install_rhino_ready.sh      and away again: bash tools/install_rhino_ready.sh --undo      (no sudo)
set -euo pipefail
dir="$HOME/Library/Application Support/BladeRhinoReady"; job="$HOME/Library/LaunchAgents/local.blade.rhino-ready.plist"
[ "$(id -u)" -ne 0 ] || { echo "STOPPED: run it without sudo"; exit 1; }
if [ "${1:-}" = --undo ]; then launchctl bootout "gui/$(id -u)/local.blade.rhino-ready" 2>/dev/null || true; rm -f "$job" "$dir/ready.sh"; rmdir "$dir" 2>/dev/null || true; echo "DONE: Rhino no longer opens at login."; exit 0; fi
mkdir -p "$dir" "$HOME/Library/LaunchAgents"
cat > "$dir/ready.sh" <<'R'
#!/bin/bash
# Opens Rhino 9 hidden once after the login, when the laptop has become calm, so that a click on it shows it at once. Made by tools/install_rhino_ready.sh.
app="/Applications/Rhino 9.app"; [ -d "$app" ] || exit 0
for i in $(seq 60); do                                  # at most 10 minutes; not on battery, not while apps are being prepared
  sleep 10; [ "$i" -ge 3 ] || continue
  pgrep -xq Rhinoceros && exit 0
  pmset -g batt | grep -q "AC Power" || continue
  pgrep -xq hao && continue; pgrep -xq dotnet_ahead && continue
  [ "$(sysctl -n vm.loadavg | awk '{print ($2 < 4)}')" = 1 ] || continue
  open -g -j -a "$app"; exit 0
done
R
chmod 755 "$dir/ready.sh"
cat > "$job" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>Label</key><string>local.blade.rhino-ready</string><key>ProgramArguments</key><array><string>/bin/bash</string><string>$dir/ready.sh</string></array>
<key>RunAtLoad</key><true/><key>AbandonProcessGroup</key><true/><key>LimitLoadToSessionType</key><string>Aqua</string></dict></plist>
P
plutil -lint -s "$job"; echo "DONE: from the next login Rhino opens hidden when the laptop is calm (on the charger only)."

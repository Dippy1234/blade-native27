#!/bin/bash
# Removes GOG Galaxy, its two helpers and its settings. Games and the downloaded installer are left alone.   sudo bash tools/remove_gog.sh
[ "$(id -u)" -eq 0 ] && [ -n "$SUDO_USER" ] && [ "$SUDO_USER" != root ] || { echo "STOPPED: run it with sudo"; exit 1; }
if pgrep -xq "GOG Galaxy"; then echo "STOPPED: GOG Galaxy is open. Quit it first."; exit 1; fi
uid=$(id -u "$SUDO_USER"); home=$(/usr/bin/dscl . -read "/Users/$SUDO_USER" NFSHomeDirectory | cut -d' ' -f2-)
[ -d "$home/Library" ] || { echo "STOPPED: no home folder"; exit 1; }
launchctl bootout "gui/$uid/com.gog.galaxy.commservice" 2>/dev/null
launchctl bootout system/com.gog.galaxy.ClientService 2>/dev/null
left=0
for f in "/Applications/GOG Galaxy.app" /Library/LaunchDaemons/com.gog.galaxy.ClientService.plist /Library/LaunchAgents/com.gog.galaxy.commservice.plist \
  /Library/PrivilegedHelperTools/com.gog.galaxy.ClientService /Users/Shared/GOG.com "$home/Library/Application Support/GOG.com" \
  "$home/Library/Application Support/GOG Galaxy" "$home/Library/Application Support/GOG Sp. z o.o." "$home/Library/Caches/GOG Sp. z o.o." \
  "$home/Library/Preferences/com.gog.galaxy.cef.renderer.plist" "$home/Library/Logs/GOG Galaxy Overlay_debug.log"; do
  [ -e "$f" ] || continue
  rm -rf "$f"; if [ -e "$f" ]; then echo "still there: $f"; left=1; else echo "removed: $f"; fi
done
for p in com.gog.galaxy com.gog.galaxy-redists; do pkgutil --pkg-info "$p" >/dev/null 2>&1 && pkgutil --forget "$p" >/dev/null; done
[ $left = 0 ] && echo "DONE: GOG Galaxy is gone."

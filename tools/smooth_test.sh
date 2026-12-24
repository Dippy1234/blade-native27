#!/bin/bash
# Tries macOS's own switch "enableWSAA" off: with it on, CoreDisplay stays in "changing over" here and does all its colour work for every picture.
#   sudo bash tools/smooth_test.sh         for ONE start: a small job takes the setting away again a minute after the next start
#   sudo bash tools/smooth_test.sh --keep  it stays           --undo  it goes away for good           --check  look only
set -euo pipefail
pref="${BLADE_TEST_ROOT:-}/Library/Preferences/com.apple.CoreDisplay"; job="${BLADE_TEST_ROOT:-}/Library/LaunchDaemons/local.blade.smoothtest.plist"; mode="${1:-}"
stop() { echo "STOPPED: $1"; exit 1; }
file="$pref.plist"; pb=/usr/libexec/PlistBuddy                 # the file itself: it is read at the start of WindowServer
now() { [ -e "$file" ] && $pb -c "Print :enableWSAA" "$file" 2>/dev/null || echo "not set"; }
off() { [ -e "$file" ] && $pb -c "Delete :enableWSAA" "$file" >/dev/null 2>&1 || true; $pb -c "Add :enableWSAA bool false" "$file" >/dev/null; chmod 644 "$file"; [ "$(now)" = false ] || stop "the setting was not written"; sync; }
case "$mode" in ""|--keep|--undo) ;; --check) echo "enableWSAA: $(now). Goes away by itself: $([ -e "$job" ] && echo yes || echo no)."; exit 0;; *) stop "unknown option $mode";; esac
[ -n "${BLADE_TEST_ROOT:-}" ] || [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
if [ "$mode" = --keep ]; then rm -f "$job"; off; echo "DONE: it stays."; exit 0; fi
if [ "$mode" = --undo ]; then rm -f "$job"; if [ -e "$file" ]; then $pb -c "Delete :enableWSAA" "$file" >/dev/null 2>&1 || true; fi; sync; [ "$(now)" = "not set" ] || stop "the setting is still there"; echo "DONE: it is gone. Restart to be as before."; exit 0; fi
# the way back first, then the setting
cat > "$job.new" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>local.blade.smoothtest</string>
<key>ProgramArguments</key><array><string>/bin/sh</string><string>-c</string><string>sleep 60; /usr/libexec/PlistBuddy -c 'Delete :enableWSAA' '$file'; /bin/sync</string></array>
<key>RunAtLoad</key><true/>
</dict></plist>
P
plutil -lint -s "$job.new" || stop "the job is damaged"
[ -n "${BLADE_TEST_ROOT:-}" ] || chown root:wheel "$job.new"
chmod 644 "$job.new"; mv "$job.new" "$job"
off
echo "DONE: it is on for the next start only. Restart now."

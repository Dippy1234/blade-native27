#!/bin/bash
# Tries a setting of our graphics translator on the desktop: drawing calls are worked out at once instead of on a second thread.
# A program reads the setting only when it starts. "try" sets it, logs you out so that WindowServer starts again, and takes the file away by itself after
# two minutes: a restart always brings the old way back.   sudo bash tools/at_call.sh try|keep|off
[ "$(id -u)" = 0 ] || { echo "STOPPED: run it with sudo."; exit 1; }
f=/var/tmp/xnu-cpu-metal-at-call
make() { rm -f "$f"; ( set -C; : > "$f" ) && chmod 644 "$f"; }
case "${1:-}" in
  try) echo "This closes ALL apps without saving, and the login window comes."; printf "Is your work saved? Type yes: "; read -r answer
    [ "$answer" = yes ] || { echo "Nothing was done."; exit 0; }
    make || { echo "STOPPED: could not write $f"; exit 1; }
    /usr/bin/perl -MPOSIX -e 'exit if fork; setsid; $SIG{HUP}="IGNORE"; exit if fork; open STDIN,"</dev/null"; open STDOUT,">/dev/null"; open STDERR,">/dev/null"; sleep 120; unlink $ARGV[0]' "$f"
    sync; killall -HUP WindowServer;;
  keep) make && echo "On from the next login or restart, for every program. Off again: sudo bash $0 off";;
  off) rm -f "$f"; echo "Off from the next restart.";;
  *) echo "STOPPED: write try, keep or off at the end"; exit 1;;
esac

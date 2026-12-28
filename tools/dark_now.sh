#!/bin/bash
# Does the dark laptop rest deeply by itself (rootprobe/screen_dark.inc)? About 75 seconds, dark. Changes nothing.
#   sudo bash tools/dark_now.sh        Result: build/dark-now.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
wait_for="$(sysctl -n debug.blade_dark_off 2>/dev/null)" || { echo "STOPPED: the new kernel is not running"; exit 1; }
out=build/dark-now.txt; PY="$(eval echo "~$(stat -f %Su build)")/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12"; T="$(mktemp -d)"; trap 'caffeinate -u -t 2; rm -rf "$T"' EXIT; trap 'exit 1' INT TERM HUP
up() { echo $(($(date +%s) - $(sysctl -n kern.boottime | sed 's/^{ sec = \([0-9]*\).*/\1/'))); }
if [ "$(up)" -lt 600 ]; then echo "The laptop started less than 10 minutes ago. Waiting $(((600 - $(up)) / 60 + 1)) minutes by itself. Leave this window open."; while [ "$(up)" -lt 600 ]; do sleep 5; done; fi
numbers() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>))'; }
echo "$(date '+%F %T') up $(up) s, $(pmset -g batt | head -1), off after $wait_for s, $(sysctl -n debug.blade_fan_heat) degrees" > "$out"
echo "Save your work first. The screen goes dark for about a minute and comes back by itself. Do not touch anything."; sleep 5
pmset displaysleepnow; sleep 40
a="$(numbers)"; t=$SECONDS; sleep 25; b="$(numbers)"; t=$((SECONDS - t))
sysctl debug.blade_rest_try >> "$out"; sysctl debug.blade_screen_deep >> "$out"
caffeinate -u -t 2; sleep 2
# shellcheck disable=SC2086
perl -e 'my ($s,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my $none=18446744073709551615; my $u=1/(1<<(($a[1]>>8)&31)); my @n=qw(chip cores graphics memory laptop); my $l="dark, by itself:";
  for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $l.=sprintf(" %s %.1f W,",$n[$i],$e*$u/$s); }
  my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $l.=" resting"; for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none||$t<=0; $l.=sprintf(" %s %.0f%%",$k[$i],100*($y-$x)/$t); } print "$l\n"' "$t" $a $b >> "$out"
sysctl -b debug.blade_screen_deep_file > "$T/deep"; "$PY" -I tools/deep_words.py "$T/deep" >> "$out" 2>&1 || echo "the reader failed" >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
again() { echo "RESTARTED" >> "$out"; sync; shutdown -r now; exit 1; }
! grep -q 'DID NOT COME BACK' "$out" || again
echo; echo "Do you see this, and is the picture right? Press Return. Without it the laptop restarts in 60 seconds."
perl -MPOSIX -e 'tcflush(0, TCIFLUSH)'
if ! read -r -t 60 _; then again; fi
echo "seen by the owner" >> "$out"; echo "DONE. Tell Claude: done"

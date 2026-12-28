#!/bin/bash
# What keeps the dark laptop from deeper rest, by the chip's own answers; and which waits must be overlooked while the screen is really off? About 75 seconds, dark. Everything is put back.
#   sudo bash tools/sleep_why.sh        Result: build/sleep-why.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
sysctl -n debug.blade_screen_deep >/dev/null 2>&1 || { echo "STOPPED: the new kernel is not running"; exit 1; }
fw=build/display-firmware/tgl_dmc_ver2_12.bin
[ "$(shasum -a 256 "$fw" 2>/dev/null | cut -d' ' -f1)" = 3c013ef0ad96ba73aee8e5bd04a8e27cc9b1c6e9183b1a83ce124485f325afca ] || { echo "STOPPED: the display firmware file is missing or changed"; exit 1; }
out=build/sleep-why.txt; PY="$(eval echo "~$(stat -f %Su build)")/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12"; T="$(mktemp -d)"
after="$(sysctl -n debug.blade_dark_off 2>/dev/null || echo 0)"; sysctl debug.blade_dark_off=0 >/dev/null 2>&1      # by hand here, not by itself
back() { trap - EXIT; sysctl debug.blade_dark_off="$after" >/dev/null 2>&1; sysctl debug.blade_screen_deep=0 >/dev/null; sysctl debug.blade_rest_try=0 >/dev/null; caffeinate -u -t 2; rm -rf "$T"; }
trap back EXIT; trap 'exit 1' INT TERM HUP
used() { ps -axo time,comm | awk '/\/WindowServer$/{split($1,t,":"); print t[1]*60+t[2]; exit}'; }
numbers() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>))'; }
part() { local a b t w; a="$(numbers)"; w="$(used)"; t=$SECONDS; sysctl -b debug.blade_rest_why > "$T/a"; sleep 11; sysctl -b debug.blade_rest_why > "$T/b"; b="$(numbers)"; t=$((SECONDS - t))
  # shellcheck disable=SC2086
  perl -e 'my ($n,$s,$w,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my $none=18446744073709551615; my $u=1/(1<<(($a[1]>>8)&31)); my @n=qw(chip cores graphics memory laptop); my $l="$n:";
    for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $l.=sprintf(" %s %.1f W,",$n[$i],$e*$u/$s); }
    my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $l.=" resting"; for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none||$t<=0; $l.=sprintf(" %s %.0f%%",$k[$i],100*($y-$x)/$t); }
    printf "%s, WindowServer %.1f%%\n",$l,100*$w/$s' "$1" "$t" "$(echo "$(used) - $w" | bc)" $a $b >> "$out"; }
up() { echo $(($(date +%s) - $(sysctl -n kern.boottime | sed 's/^{ sec = \([0-9]*\).*/\1/'))); }
if [ "$(up)" -lt 600 ]; then        # just after a start the laptop is hot and busy, the NVIDIA chip is still on: the numbers mean nothing
  echo "The laptop started less than 10 minutes ago. Waiting $(((600 - $(up)) / 60 + 1)) minutes by itself, then the test begins. Leave this window open."
  while [ "$(up)" -lt 600 ]; do sleep 5; done
fi
echo "$(date '+%F %T') up $(($(date +%s) - $(sysctl -n kern.boottime | sed 's/^{ sec = \([0-9]*\).*/\1/'))) s, $(pmset -g batt | head -1), $(sysctl -n debug.blade_fan_heat) degrees" > "$out"
echo "Save your work first: if the screen does not come back, the laptop restarts by itself."; echo "The screen goes dark for about a minute and comes back by itself. Do not touch anything."; sleep 5
pmset displaysleepnow; sleep 10
part "dark, as it is"
"$PY" -I tools/sleep_why.py "$T/a" "$T/b" > "$T/first" 2>&1
"$PY" -I tools/deep_words.py --give "$fw" >> "$out" 2>&1 || echo "refused: the firmware file" >> "$out"
off() { sysctl debug.blade_screen_deep=7 >/dev/null || echo "refused: screen off, $1" >> "$out"; }
on() { sysctl debug.blade_screen_deep=0 >/dev/null; sysctl -b debug.blade_screen_deep_file > "$T/deep"; echo "after $1:" >> "$out"; "$PY" -I tools/deep_words.py "$T/deep" >> "$out" 2>&1 || { echo "the reader failed: no more trials" >> "$out"; exit 1; }
  ! grep -q 'DID NOT COME BACK' "$out" || { sync; restart; }; }
restart() { trap - EXIT; [ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; echo "The screen did not come back: the laptop restarts." ; echo "RESTARTED by the test" >> "$out"; sync; shutdown -r now; exit 1; }
for i in 1 2 3 4 5; do off "short $i"; sleep 1; on "short $i"; sleep 1; done          # does it come back every time?
wish() { sysctl debug.blade_rest_try="$1" >/dev/null || echo "refused: $2" >> "$out"; sleep 1; part "dark, screen really off, $2"; }
off "long"; sleep 1
wish 2097152 "touch overlooked"                                    # bit 21
wish 35651586 "touch, Wi-Fi port overlooked, Wi-Fi link rests"     # and bits 1, 25
wish 35651602 "touch, Wi-Fi, USB overlooked"                       # and bit 4
wish 41943039 "all overlooked"                                     # bits 0 to 22, 25
on "long"
sysctl debug.blade_rest_try=0 >/dev/null
cat "$T/first" >> "$out"; echo "--- at the end:" >> "$out"
"$PY" -I tools/sleep_why.py "$T/a" "$T/b" >> "$out" 2>&1
back; echo; echo "Do you see this, and is the picture right? Press Return. Without it the laptop restarts in 60 seconds."
perl -MPOSIX -e 'tcflush(0, TCIFLUSH)'      # keys pressed in the dark do not count
if ! read -r -t 60 _; then restart; fi; echo "seen by the owner" >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"
[ "$(grep -c '^dark' "$out")" = 5 ] && grep -q 'controller answers' "$out" && echo "DONE. Tell Claude: done" || echo "Not complete. Paste this to Claude."

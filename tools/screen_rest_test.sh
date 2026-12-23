#!/bin/bash
# Lets the memory rest between two refills of the screen, then also with the screen dark, and measures. About 80 seconds. Afterwards as before.
#   sudo bash tools/screen_rest_test.sh        Result: build/screen-rest-test.txt
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
before=$(sysctl -n debug.blade_screen_rest 2>/dev/null) || { echo "STOPPED: this version is not running yet. Install it and restart first."; exit 1; }
out=build/screen-rest-test.txt; log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
trap 'sysctl debug.blade_screen_rest="$before" >/dev/null' EXIT; trap 'exit 1' INT TERM HUP
power() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>)), "\n"'; }
look() { sysctl -b debug.blade_screen_rest_look | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>)), "\n"'; }
part() { local a b c d; echo "trying: $1" >> "$out"; sync; a=$(power); c=$(look); sleep "$2"; b=$(power); d=$(look)
  # shellcheck disable=SC2086
  perl -e '
    my ($name,$s,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my @c=@v[30..37]; my @d=@v[38..45]; my $none=18446744073709551615; my $unit=1/(1<<(($a[1]>>8)&31));
    my @n=qw(package cores graphics memory laptop); my $line="$name:";
    for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $line.=sprintf(" %s %.1f W,",$n[$i],$e*$unit/$s); }
    $line.=sprintf(" deepest screen level %d (%d us), ran dry %d of %d,",$d[1],$d[6],$d[2]-$c[2],$d[3]-$c[3]); my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $line.=" whole chip resting"; my $any=0;
    for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none; my $p=100*($y-$x)/$t; next if $p<0.5; $any=1; $line.=sprintf(" %s %.0f%%",$k[$i],$p); }
    $line.=" never" unless $any; print "$line\n"' "$1" "$2" $a $b $c $d | tee -a "$out"; }
echo "== $(date '+%F %T') $(pmset -g batt | head -1 | cut -c1-60), processor $(sysctl -n debug.blade_idle), graphics $(sysctl -n debug.blade_gpu_rest)" > "$out"
echo "Leave the laptop alone until it says DONE. Watch the picture for flicker."
sysctl debug.blade_screen_rest=0 >/dev/null; sleep 3; part "as before" 12
sysctl debug.blade_screen_rest=1 >/dev/null; sleep 4; part "memory rests" 14
[ "$(look | cut -d' ' -f5)" = 0 ] || echo "The screen ran dry: it was switched off again by itself." | tee -a "$out"
echo "Now the screen goes dark for about 20 seconds. It comes back by itself; do not press a key."; sleep 2
( sleep 40; caffeinate -u -t 2 ) </dev/null >/dev/null 2>&1 &             # should this script be stopped in the dark
sysctl debug.blade_screen_rest=1 >/dev/null; pmset displaysleepnow; sleep 3; part "screen dark" 7
caffeinate -u -t 2; sleep 1
sysctl debug.blade_screen_rest=2 >/dev/null; sleep 1; pmset displaysleepnow; sleep 3; part "screen dark, picture not read" 7
caffeinate -u -t 2; sleep 1; echo "dark without reading: $(look | cut -d' ' -f6) times" >> "$out"
sysctl debug.blade_screen_rest="$before" >/dev/null; sleep 1
LC_ALL=C grep -a 'blade-supply: \(times\|deeper\|the screen ran\)' "$log" | tail -8 | cut -c1-260 >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
echo "DONE, tell Claude: done"

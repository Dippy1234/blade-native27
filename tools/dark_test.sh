#!/bin/bash
# The screen goes dark for about 40 seconds and comes back by itself; how much power does the laptop take meanwhile?
#   sudo bash tools/dark_test.sh        Result: build/dark-test.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
rest=$(sysctl -n debug.blade_screen_rest 2>/dev/null) || { echo "STOPPED: this kernel does not have it"; exit 1; }
[ "$rest" = 3 ] || sysctl debug.blade_screen_rest=3 >/dev/null 2>&1     # kernel fn0hfnbj does not switch it on at the start
[ "$(sysctl -n debug.blade_screen_rest)" = 3 ] || { echo "STOPPED: the new kernel is not running"; exit 1; }
out=build/dark-test.txt; trap 'caffeinate -u -t 2' EXIT; trap 'exit 1' INT TERM HUP
numbers() { sysctl -b "$1" | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>)), "\n"'; }
echo "The screen goes dark for about 40 seconds and comes back by itself. Do not touch anything."; sleep 3
pmset displaysleepnow; sleep 8; a=$(numbers debug.blade_power); t=$SECONDS; sleep 15; in=$(numbers debug.blade_screen_rest_look); sleep 15; b=$(numbers debug.blade_power); t=$((SECONDS - t))
caffeinate -u -t 2; sleep 2; after=$(numbers debug.blade_screen_rest_look)
# shellcheck disable=SC2086
perl -e 'my ($s,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my $none=18446744073709551615; my $unit=1/(1<<(($a[1]>>8)&31)); my @n=qw(chip cores graphics memory laptop); my $l="dark:";
  for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $l.=sprintf(" %s %.1f W,",$n[$i],$e*$unit/$s); }
  my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $l.=" whole chip resting"; for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none||$t<=0; my $p=100*($y-$x)/$t; $l.=sprintf(" %s %.0f%%",$k[$i],$p) if $p>=0.5; } print "$l\n"' "$t" $a $b > "$out"
{ echo "while dark: $in"; echo "lit again:  $after"; echo "fan $(sysctl -n debug.blade_fan_rpm) rpm, $(sysctl -n debug.blade_fan_heat) degrees"; } >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"
cat "$out"; echo "DONE, tell Claude: done, and whether the picture came back clean"

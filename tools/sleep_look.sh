#!/bin/bash
# What keeps the laptop warm and the fan turning while it "sleeps" (screen dark), and does the controller's quiet fan mode help? About 2.5 minutes:
# a fan needs most of a minute to settle. Changes only the fan's mode, and puts it back.   sudo bash tools/sleep_look.sh    Result: build/sleep-look.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
held=$(sysctl -n debug.blade_fan_held 2>/dev/null) || { echo "STOPPED: the fan driver is not running"; exit 1; }
if pgrep -f 'build_all.sh|m2v_build.sh' >/dev/null; then echo "STOPPED: a build is running, that would spoil the numbers. Wait for Claude's message."; exit 1; fi
out=build/sleep-look.txt
trap 'sysctl debug.blade_fan_held="$held" >/dev/null; caffeinate -u -t 2' EXIT; trap 'exit 1' INT TERM HUP
power() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>)), "\n"'; }
fan() { echo "$(sysctl -n debug.blade_fan_rpm) rpm, $(sysctl -n debug.blade_fan_heat) degrees, mode $(sysctl -n debug.blade_fan_mode)"; }
part() { local a b t; { echo; echo "== $1"; echo "start: $(fan)"; } >> "$out"; a=$(power); t=$SECONDS
  top -l 2 -s 25 -o cpu -n 14 -stats pid,command,cpu,idlew,power 2>/dev/null </dev/null | awk '/^PID/{n++} n==2' > "$out.top"
  echo "middle: $(fan)" >> "$out"; sleep 25; echo "end: $(fan)" >> "$out"; b=$(power)
  # shellcheck disable=SC2086
  perl -e 'my ($s,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my $none=18446744073709551615; my $unit=1/(1<<(($a[1]>>8)&31)); my @n=qw(chip cores graphics memory laptop); my $l="power:";
    for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $l.=sprintf(" %s %.1f W,",$n[$i],$e*$unit/$s); }
    my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $l.=" whole chip resting"; my $any=0; for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none||$t<=0; my $p=100*($y-$x)/$t; next if $p<0.5; $any=1; $l.=sprintf(" %s %.0f%%",$k[$i],$p); }
    $l.=" never" unless $any; print "$l\n"' "$((SECONDS - t))" $a $b >> "$out"; cat "$out.top" >> "$out"; rm -f "$out.top"; sync; }
echo "$(date '+%F %T') $(pmset -g batt | head -1 | cut -c1-50), screens $(ioreg -r -c IOFramebuffer 2>/dev/null </dev/null | grep -c 'IOFramebuffer\|class ')" > "$out"
echo "The screen goes dark for about 2.5 minutes. Do not touch anything. LISTEN to the fan: does it get quieter in the second half?"; sleep 4
sysctl debug.blade_fan_held=0 >/dev/null; pmset displaysleepnow; sleep 5; part "dark, as it is now"
sysctl debug.blade_fan_held=2 >/dev/null; sleep 6; part "dark, quiet fan mode"
{ echo; echo "== who keeps it awake"; pmset -g assertions 2>/dev/null </dev/null | grep -E 'pid [0-9]+' | cut -c1-130; } >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"
grep -E '^==|^(start|middle|end|power):' "$out"; echo "DONE, tell Claude: done, and what you heard"

#!/bin/bash
# What keeps the laptop from resting deeply while the screen is dark? About 70 seconds: dark as it is, then dark without Wi-Fi. Both are put back.
#   sudo bash tools/sleep_find.sh        Result: build/sleep-find.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
[ "$(sysctl -n debug.blade_screen_rest 2>/dev/null)" = 3 ] || { echo "STOPPED: the dark-screen saving is off. Tell Claude."; exit 1; }
out=build/sleep-find.txt; wifi="$(networksetup -listallhardwareports | awk '/Wi-Fi/{getline; print $2; exit}')"
was="$(networksetup -getairportpower "$wifi" 2>/dev/null | awk '{print $NF}')"
back() { trap - EXIT; [ "$was" != On ] || networksetup -setairportpower "$wifi" on; caffeinate -u -t 2; }
trap back EXIT; trap 'exit 1' INT TERM HUP
numbers() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>))'; }
part() { local a b t; a="$(numbers)"; t=$SECONDS; top -l 2 -s 14 -n 14 -o power -stats pid,command,cpu,idlew,power > build/.sleep-top 2>/dev/null; b="$(numbers)"; t=$((SECONDS - t))
  # shellcheck disable=SC2086
  perl -e 'my ($n,$s,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my $none=18446744073709551615; my $u=1/(1<<(($a[1]>>8)&31)); my @n=qw(chip cores graphics memory laptop); my $l="$n:";
    for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $l.=sprintf(" %s %.1f W,",$n[$i],$e*$u/$s); }
    my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $l.=" whole chip resting"; for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none||$t<=0; $l.=sprintf(" %s %.0f%%",$k[$i],100*($y-$x)/$t); }
    $l.=sprintf(", limit %#x",$b[14]) if $b[14]!=$none; print "$l\n"' "$1" "$t" $a $b >> "$out"
  awk '/^PID/{n++} n==2' build/.sleep-top >> "$out"; rm -f build/.sleep-top; }
echo "$(date '+%F %T') $(pmset -g batt | head -1), fan $(sysctl -n debug.blade_fan_rpm) rpm, $(sysctl -n debug.blade_fan_heat) degrees" > "$out"
echo "The screen goes dark for about a minute and comes back by itself. Wi-Fi is off for half of it. Do not touch anything."; sleep 3
pmset displaysleepnow; sleep 10; part "dark, as it is"
if [ "$was" = On ]; then networksetup -setairportpower "$wifi" off; sleep 6; part "dark, without Wi-Fi"; fi
back; [ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"
[ "$(grep -c 'whole chip resting' "$out")" -ge 1 ] && echo "DONE. Tell Claude: done" || echo "Not complete. Paste this to Claude."

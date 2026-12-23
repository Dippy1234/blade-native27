#!/bin/bash
# Lets the graphics part sleep when it has no work, for about a minute, and measures. Afterwards both kinds of rest are as before; a restart also
# turns them off.     sudo bash tools/gpu_rest_test.sh [2]       Result: build/gpu-rest-test.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
sysctl -n debug.blade_gpu_rest >/dev/null 2>&1 || { echo "STOPPED: this version is not running yet. Install it and restart first."; exit 1; }
how=1; [ "${1:-}" != 2 ] || how=2
out=build/gpu-rest-test.txt; before=$(sysctl -n debug.blade_idle); log="${BLADE_LOG:-/private/var/db/blade-boot.log}"
trap 'sysctl debug.blade_gpu_rest=0 debug.blade_idle="$before" >/dev/null' EXIT; trap 'exit 1' INT TERM HUP
power() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>)), "\n"'; }
rest() { sysctl -b debug.blade_gpu_rest_look | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>)), "\n"'; }
part() { local a b c d
  echo "trying: $1" >> "$out"; sync; sleep 4; a=$(power); c=$(rest); sleep 14; b=$(power); d=$(rest)
  # shellcheck disable=SC2086
  perl -e '
    my ($name,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my @c=@v[30..37]; my @d=@v[38..45]; my $none=18446744073709551615; my $unit=1/(1<<(($a[1]>>8)&31));
    my $s=14; my @n=qw(package cores graphics memory laptop); my $line="$name:";
    for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $line.=sprintf(" %s %.1f W,",$n[$i],$e*$unit/$s); }
    my $r=$d[2]-$c[2]; $r+=4294967296 if $r<0; $line.=sprintf(" graphics asleep %.0f%%, naps %d, settings lost %d, longest wake %d us, hangs %d,",$r*1.28e-6/$s*100,$d[4]-$c[4],$d[5],$d[6],$d[7]);
    my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $line.=" whole chip resting";  my $any=0;
    for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none; my $p=100*($y-$x)/$t; next if $p<0.5; $any=1; $line.=sprintf(" %s %.0f%%",$k[$i],$p); }
    $line.=" never" unless $any; print "$line\n"' "$1" $a $b $c $d | tee -a "$out"; }
echo "== $(date '+%F %T') $(pmset -g batt | head -1 | cut -c1-60)" > "$out"
echo "Leave the laptop alone until it says DONE. The picture must stay as it is."
sysctl debug.blade_gpu_rest=0 debug.blade_idle=4 >/dev/null; part "processor rest only"
sysctl debug.blade_gpu_rest=$how >/dev/null; part "graphics sleep too"
[ "$(sysctl -n debug.blade_gpu_rest)" != 0 ] || echo "The graphics sleep switched itself off." | tee -a "$out"
echo "Now move a window or scroll for 15 seconds."; part "while moving things"
sysctl debug.blade_gpu_rest=0 debug.blade_idle="$before" >/dev/null; sleep 1
LC_ALL=C grep -a 'blade-gpu-rest:' "$log" | tail -12 | cut -c1-220 >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
echo "DONE, tell Claude: done"

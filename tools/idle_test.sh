#!/bin/bash
# Tries deeper rest for the idle processor, one level after the other, 18 seconds each, and measures. Afterwards it is off again; a restart also
# turns it off.      sudo bash tools/idle_test.sh          Result: build/idle-test.txt. About 1.5 minutes.
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
sysctl -n debug.blade_idle >/dev/null 2>&1 || { echo "STOPPED: this version is not running yet. Install it and restart first."; exit 1; }
out=build/idle-test.txt
trap 'sysctl debug.blade_idle=0 >/dev/null' EXIT; trap 'exit 1' INT TERM HUP
read_all() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>)), "\n"'; }
show() { perl -e '
  my ($level,$secs,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my $none=18446744073709551615; my $unit=1/(1<<(($a[1]>>8)&31));
  my @n=qw(package cores graphics memory laptop); my $line="level $level:";
  for my $i (0..4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $d=($y&0xffffffff)-($x&0xffffffff); $d+=4294967296 if $d<0; $line.=sprintf(" %s %.1f W,",$n[$i],$d*$unit/$secs); }
  my $t=$b[0]-$a[0]; my @c=qw(C2 C3 C6 C7 C8 C9 C10); $line.=" deep rest"; my $any=0;
  for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none; my $p=100*($y-$x)/$t; next if $p<0.5; $any=1; $line.=sprintf(" %s %.0f%%",$c[$i],$p); }
  $line.=" none" unless $any; $line.=sprintf(", limit %#x",$b[14]&0xffffffff); print "$line\n"' "$@"; }
echo "== $(date '+%F %T') $(pmset -g batt | head -1 | cut -c1-60)" > "$out"
echo "Leave the laptop alone until it says DONE."
for level in 0 1 2 3 4; do
  echo "trying level $level" >> "$out"; sync; sleep 1        # if the laptop stops here, the file says at which level
  sysctl debug.blade_idle=$level >/dev/null || break
  sleep 3; a=$(read_all); sleep 14; b=$(read_all)
  # shellcheck disable=SC2086
  show $level 14 $a $b | tee -a "$out"
done
sysctl debug.blade_idle=0 >/dev/null
echo "can: $(sysctl -n debug.blade_idle_can) (1: this processor can)" >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
echo "DONE, tell Claude: done"

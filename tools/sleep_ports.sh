#!/bin/bash
# Is it the USB-C part that keeps the dark laptop out of its deepest rest (rootprobe/rest_ports.h)? About 80 seconds, dark. Everything is put back.
#   sudo bash tools/sleep_ports.sh        Result: build/sleep-ports.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
wait_for="$(sysctl -b debug.blade_rest_ports >/dev/null 2>&1 && sysctl -n debug.blade_dark_off 2>/dev/null)" || { echo "STOPPED: the new kernel is not running"; exit 1; }
out=build/sleep-ports.txt; PY="$(eval echo "~$(stat -f %Su build)")/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12"; T="$(mktemp -d)"; trap 'caffeinate -u -t 2; rm -rf "$T"' EXIT; trap 'exit 1' INT TERM HUP
up() { echo $(($(date +%s) - $(sysctl -n kern.boottime | sed 's/^{ sec = \([0-9]*\).*/\1/'))); }
if [ "$(up)" -lt 600 ]; then echo "The laptop started less than 10 minutes ago. Waiting $(((600 - $(up)) / 60 + 1)) minutes by itself. Leave this window open."; while [ "$(up)" -lt 600 ]; do sleep 5; done; fi
numbers() { sysctl -b debug.blade_power | perl -e 'local $/; print join(" ", unpack("Q<*", <STDIN>))'; }
echo "$(date '+%F %T') up $(up) s, $(pmset -g batt | head -1), off after $wait_for s, $(sysctl -n debug.blade_fan_heat) degrees" > "$out"
work() { { sysctl -b debug.blade_gpu_rest_look; sysctl -b debug.blade_gpu_use; } | perl -e 'local $/; my @v=unpack("Q<*",<STDIN>); print "$v[2] $v[4] $v[8] $v[9]"'; }
part() { local a b t g; g="$(work)"; a="$(numbers)"; t=$SECONDS; sleep 14; b="$(numbers)"; t=$((SECONDS - t))
  # shellcheck disable=SC2086
  perl -e 'my ($l,$s,@v)=@ARGV; my @a=@v[0..14]; my @b=@v[15..29]; my $none=18446744073709551615; my $u=1/(1<<(($a[1]>>8)&31)); my @n=qw(chip cores graphics memory laptop); $l.=":";
    for my $i (0,1,2,4){ my($x,$y)=($a[2+$i],$b[2+$i]); next if $x==$none||$y==$none; my $e=($y&0xffffffff)-($x&0xffffffff); $e+=4294967296 if $e<0; $l.=sprintf(" %s %.1f W,",$n[$i],$e*$u/$s); }
    my $t=$b[0]-$a[0]; my @k=qw(C2 C3 C6 C7 C8 C9 C10); $l.=" resting"; for my $i (0..6){ my($x,$y)=($a[7+$i],$b[7+$i]); next if $x==$none||$y==$none||$t<=0; $l.=sprintf(" %s %.0f%%",$k[$i],100*($y-$x)/$t); } print "$l\n"' "$1" "$t" $a $b >> "$out"
  # shellcheck disable=SC2046,SC2086
  perl -e 'my @v=@ARGV; my $s=($v[7]-$v[3])/1e9; printf "  graphics: asleep %.0f%%, at work %.1f%%, %.1f naps a second\n",($v[4]-$v[0])*1.28e-4/$s,($v[6]-$v[2])/1e7/$s,($v[5]-$v[1])/$s if $s>0' $g $(work) >> "$out"; }
says() { sysctl -b debug.blade_rest_ports | perl -e 'local $/; my @v=unpack("L<*",<STDIN>); my @w=("left alone","rests","came back","not there","something plugged in","would forget","does not stop","LOST","refused"); my @n=("Thunderbolt port 1","Thunderbolt port 2","Thunderbolt chip","USB-C");
  print "  $n[$_]: went: $w[$v[$_]], now: $w[$v[4+$_]], settings given back $v[12+$_]\n" for 0..3; printf "  waits C8 %#x C9 %#x C10 %#x switches %#x\n",@v[8..11]' >> "$out"; }
try() { sysctl debug.blade_rest_try="$1" >/dev/null || echo "refused: $2" >> "$out"; sleep 1; part "$2"; }
echo "Take everything out of the USB-C sockets that is not the charger, and save your work."; echo "The screen goes dark for about 80 seconds and comes back by itself. Do not touch anything."; sleep 8
pmset displaysleepnow; sleep 33
echo "before: $(sysctl debug.blade_rest_try)" >> "$out"
part "dark as usual"
try 102760450 "and the Thunderbolt part rests"      # bits 1, 21, 25 as usual, and 26
try 236978178 "and the USB-C part too"              # and 27
sysctl -b debug.blade_rest_why > "$T/b"; says
caffeinate -u -t 2; sleep 3
echo "after the light:" >> "$out"; says
"$PY" -I tools/sleep_why.py "$T/b" "$T/b" >> "$out" 2>&1
sysctl -b debug.blade_screen_deep_file > "$T/deep"; "$PY" -I tools/deep_words.py "$T/deep" >> "$out" 2>&1 || echo "the reader failed" >> "$out"
[ -z "$SUDO_USER" ] || chown "$SUDO_USER" "$out"; sync
again() { echo "RESTARTED" >> "$out"; sync; shutdown -r now; exit 1; }
! grep -q 'DID NOT COME BACK' "$out" || again
echo; echo "Do you see this, and is the picture right? Press Return. Without it the laptop restarts in 60 seconds."
perl -MPOSIX -e 'tcflush(0, TCIFLUSH)'
if ! read -r -t 60 _; then again; fi
echo "seen by the owner" >> "$out"; echo "DONE. Tell Claude: done"

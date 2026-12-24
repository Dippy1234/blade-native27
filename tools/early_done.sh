#!/bin/bash
# macOS may begin its next picture while the graphics chip still draws the last: measures a moving window without and with that. Until the next restart.
# Works only while panel_direct.sh is off.   sudo bash tools/early_done.sh test|on|off        Result of test: build/early-done.txt
[ "$(id -u)" = 0 ] || { echo "STOPPED: run it with sudo."; exit 1; }
cd "$(dirname "$0")/.." || exit 1
s=debug.blade_early_done; out=build/early-done.txt; who="$(stat -f %Su build)"; log=/private/var/db/blade-boot.log
sysctl -n $s >/dev/null 2>&1 || { echo "STOPPED: the running version does not have this yet. Install the new one first."; exit 1; }
kernel() { top -l 1 -o time -stats pid,command,time -n 12 | awk '$2=="kernel_task"{n=split($3,x,":");s=0;for(i=1;i<=n;i++)s=s*60+x[i];print s}'; }
part() {
  sysctl $s="$1" >/dev/null; sleep 1; from="$(wc -c < "$log")"; a="$(kernel)"
  echo "== early $1"; sudo -u "$who" perl -e 'alarm 30; exec @ARGV' build/tools-bin/move-test 1 2>/dev/null </dev/null
  awk -v a="$a" -v b="$(kernel)" 'BEGIN{printf "kernel_task: %.2f s of processor time in this part\n", b-a}'
  sleep 5; tail -c +"$((from + 1))" "$log" | grep -aE 'displaypipe: ([0-9]+ frames|gaps|waited|from one)|blade-panel|blade-supply' | cut -c1-230
}
case "${1:-}" in
  on|test) sysctl debug.blade_panel_direct=0 >/dev/null;;
esac
case "${1:-}" in
  on|off) [ "$1" = on ] && v=1 || v=0; sysctl $s=$v >/dev/null && echo "Early start of the next picture: $1, until the next restart.";;
  test) echo "A grey window moves on the laptop's screen, twice. Do not touch the mouse for 40 seconds. Watch for flicker or torn edges."
    { date; part 0; part 1; } > "$out" 2>&1; sysctl $s=0 >/dev/null; chown "$who" "$out"; grep -E '==|moves a second|kernel_task|gaps' "$out"; echo "DONE, it is off again. Tell Claude: done, and whether the second time looked clean.";;
  *) echo "STOPPED: write test, on or off at the end"; exit 1;;
esac

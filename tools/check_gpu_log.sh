#!/usr/bin/env bash
# Read-only diagnostics for graphics acceleration & display lag.
set -euo pipefail
LOG="/private/var/db/blade-boot.log"
echo "=== STARTUP GRAPHICS / DISPLAY / POINTER / BACKLIGHT ==="
grep -aE 'blade-(hwp:|gpu: ready|screens:|flip:|pointer:|backlight:|vbl:|screen:)|XnuDisplay:|xnudisplaypipe: (opened|frame 0|frame 1|1 MiB|CoreDisplay)' "$LOG" | head -55 || true
echo ""
echo "=== RECENT GPU / PIPE / FRAME TIMING / CPU SPEED ==="
grep -aE 'blade-(beat |gpu: [0-9]|gpu: meanwhile|pipe:|color:|backlight: set)|xnudisplaypipe:|XnuDisplay: (pointer|native backlight|the brightness)' "$LOG" | tail -45 || true
echo ""
echo "=== TOP CPU PROCESSES ==="
ps -axo pid,pcpu,pmem,comm | sort -k2 -rn | head -12 || true
OD_PID="$(pgrep -x opendirectoryd 2>/dev/null | head -1 || true)"
if [ -n "$OD_PID" ]; then
  echo ""
  echo "=== OPENDIRECTORYD TOP STACKS (1s) ==="
  /usr/bin/sample "$OD_PID" 1 5 2>/dev/null | awk '/Sort by top of stack/,/Binary Images:/' | head -20 || true
fi

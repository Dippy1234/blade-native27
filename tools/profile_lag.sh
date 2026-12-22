#!/usr/bin/env bash
# Read-only profiler: captures WindowServer call stacks while dragging + CPU MHz + crash-looping daemons.
set -euo pipefail
OUT="$(cd "$(dirname "$0")/.." && pwd)/build/profile-report.txt"
LOG="/private/var/db/blade-boot.log"

echo "Starting in 2 seconds — grab a window and KEEP DRAGGING IT for 4 seconds..."
sleep 2
echo ">>> SAMPLING WindowServer NOW (keep dragging for 4 seconds!)..."
/usr/bin/sample WindowServer 4 1 -file /tmp/ws_sample.txt >/dev/null 2>&1 || true
echo ">>> Done sampling WindowServer! Collecting system stats..."

{
  echo "=== CPU FREQUENCY / BLADE-BEAT ==="
  grep -a "blade-beat" "$LOG" | tail -15 || true
  echo ""
  echo "=== BLADE-PIPE / METAL / COLOR PASSES ==="
  grep -aE "blade-pipe:|blade-color:|XnuCpuMetal:|refused|StageSize" "$LOG" | tail -25 || true
  echo ""
  echo "=== TOP EXITED / CRASHING PROCESSES (COUNT) ==="
  grep -aE "blade-exit|blade-crash" "$LOG" | awk '{for(i=1;i<=NF;i++) if($i ~ /blade-exit|blade-crash/) {print $(i), $(i+1), $(i+2), $(i+3); break}}' | sort | uniq -c | sort -rn | head -25 || true
  echo ""
  echo "=== LATEST XNUDISPLAYPIPE + BLADE-GPU ==="
  grep -aE "xnudisplaypipe:|blade-gpu:" "$LOG" | tail -25 || true
  echo ""
  echo "=== TOP CPU PROCESSES ==="
  ps -axo pid,pcpu,pmem,comm | sort -k2 -rn | head -15 || true
  echo ""
  echo "=== WINDOWSERVER SAMPLE (TOP OF CALL GRAPH) ==="
  cat /tmp/ws_sample.txt 2>/dev/null || echo "(sample failed)"
} > "$OUT"

chown "${SUDO_USER:-$(id -un)}":staff "$OUT"
chmod 644 "$OUT"
rm -f /tmp/ws_sample.txt
echo "DONE! Saved to $OUT — tell me 'done' in chat."

#!/bin/bash
# Relies on the ABI control, source snapshots, allocator probes and pre-mount guard.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
python3 tools/firehose.py 2>&1 | tee build/firehose.log
nice -n 15 python3 tools/iig_research.py 2>&1 | tee build/iig-research.log
nice -n 15 python3 tools/link_diagnostic.py
nice -n 15 python3 tools/research_kernel.py
python3 tools/entry_dryrun.py
nice -n 15 python3 tools/driver_symbols.py | tee build/driver-symbols.log
bash test.sh

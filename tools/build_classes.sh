#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
mapfile -t keys < <(awk '/constexpr variable/{gsub("/","__",$1); print $1}' build/platform.log)
nice -n 15 python3 tools/class_layout.py "${keys[@]}" > build/classes.log
python3 tools/class_link.py

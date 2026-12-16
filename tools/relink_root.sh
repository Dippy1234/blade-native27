#!/bin/bash
# Reuse existing per-unit compilation products and regenerate each dependent link.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
# The live hardware audit is separate so the build can run with the drive unplugged.
python3 tools/root_probe.py >build/root-identity.log 2>&1
python3 tools/link_platform.py
bash link-interfaces.sh
python3 tools/control_link.py
python3 tools/class_link.py
python3 tools/link_flat.py
python3 tools/link_flat.py --extra
python3 tools/abi_link.py
python3 tools/nvram_probe.py
bash tools/build_research.sh

#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
nice -n 15 python3 tools/kernel_cpp.py >build/kernel-cpp.log
python3 tools/pseudo_devices.py
python3 tools/value_object.py >build/value.log 2>&1
python3 tools/abi_link.py 2>&1 | tee build/abi-link.log
python3 tools/map_imports.py --abi
python3 tools/nvram_probe.py

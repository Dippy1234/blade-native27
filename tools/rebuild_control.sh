#!/bin/bash
# Requires the existing platform probes, checked C objects and generated interfaces.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
bash tools/build_classes.sh 2>&1 | tee build/class-link.log
python3 tools/native_extra.py 2>&1 | tee build/native-extra.log
python3 tools/link_flat.py 2>&1 | tee build/flat-link.log
python3 tools/link_flat.py --extra 2>&1 | tee build/native-link.log
for stage in classes source flat native; do
    python3 tools/map_imports.py "--$stage"
done
python3 tools/driverkit_inputs.py
bash tools/build_abi.sh
bash test.sh

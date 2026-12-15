set -euo pipefail
umask 077
cd "$(dirname "$0")"
bash efi/build.sh
python3 tools/layout.py > build/layout.json
PYTHONPATH=tools python3 -m unittest discover -s tests -v 2>&1 | tee build/tests.log

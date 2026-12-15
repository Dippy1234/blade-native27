set -euo pipefail
umask 077
cd "$(dirname "$0")"
mkdir -p build
nice -n 15 python3 -u tools/check_build.py 2>&1 | tee "build/xnu-$(date -u +%Y%m%dT%H%M%S%N).log"

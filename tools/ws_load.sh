#!/bin/bash
# WindowServer's processor use while a small box changes colour in Safari, 30 and 60 times a second, and with nothing moving. No sudo, about 35 s.
cd "$(dirname "$0")/.." || exit 1
py="$HOME/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12"; w="$(pgrep -x WindowServer)"
sec() { ps -o time= -p "$w" | awk -F: '{print $1*60+$2}'; }
use() { a="$(sec)"; sleep 5; awk -v a="$a" -v b="$(sec)" -v n="$1" 'BEGIN{printf "%s: %.0f%% of a core\n", n, (b-a)*20}'; }
for hz in 30 60; do
  "$py" build/safari-test/serve.py "$PWD/build/safari-test/video" > build/safari-test/box.txt 2>&1 &
  sleep 1; open -a Safari "http://127.0.0.1:8127/box.html?hz=$hz"; sleep 3; use "box, $hz a second"; wait; grep changes build/safari-test/box.txt
done
sleep 2; use "nothing moving"

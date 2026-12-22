#!/bin/bash
# What WindowServer spends its time on while a small film plays in Safari, and right after it stops. Only looks. About 35 seconds.
#   sudo bash tools/look_windowserver.sh        Results: build/ws-play.txt, build/ws-still.txt
cd "$(dirname "$0")/.." || exit 1
[ "$(id -u)" -eq 0 ] || { echo "STOPPED: run it with sudo"; exit 1; }
u="${SUDO_USER:?}"; w="$(pgrep -x WindowServer | head -1)"; py="/Users/$u/.local/share/uv/python/cpython-3.12.16-macos-x86_64-none/bin/python3.12"
[ -n "$w" ] && [ -x "$py" ] || { echo "STOPPED: something is missing"; exit 1; }
sudo -u "$u" "$py" build/safari-test/serve.py "$PWD/build/safari-test/video" >/dev/null 2>&1 &
sleep 1; sudo -u "$u" open -a Safari "http://127.0.0.1:8127/video3.html?w=400&s=18" || { echo "STOPPED: Safari did not open"; exit 1; }
echo "A small film plays in Safari now. Please do not touch anything for 30 seconds."
look() { sample "$w" 6 2 -mayDie -file "$1" >/dev/null 2>&1; chown "$u" "$1"; echo "looked: $(grep -c . "$1") lines"; }
sleep 5; look build/ws-play.txt; sleep 9; look build/ws-still.txt
wait; sync; echo "DONE, tell Claude: done"

set -euo pipefail
umask 077
cd "$(dirname "$0")"
mapfile -t objects <build/generated/members
[[ ${#objects[@]} == 42 ]]
for obj in "${objects[@]}"; do
  [[ "$obj" =~ ^"$PWD"/build/generated/(mach|bsd|device|gssd|UserNotification)/[A-Za-z0-9_]+\.o$ ]]
done
ld="$HOME/w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld"
nice -n 15 "$ld" -r -arch x86_64 -platform_version macos 26.0 26.1 -o build/interfaces.o build/platform-stop.o "${objects[@]}"
llvm-nm build/interfaces.o >build/interfaces.nm
llvm-nm -u -j build/interfaces.o | LC_ALL=C sort -u >build/interfaces.unresolved
LC_ALL=C comm -23 build/platform-stop.unresolved build/interfaces.unresolved >build/interfaces.resolved
LC_ALL=C comm -13 build/platform-stop.unresolved build/interfaces.unresolved >build/interfaces.new
wc -l build/interfaces.{resolved,new,unresolved}
sha256sum build/interfaces.o

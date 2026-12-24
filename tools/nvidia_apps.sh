#!/bin/bash
# The applications that draw with the NVIDIA chip (metal/nvidia_choice.h). Everything else, and everything while the chip is not running, uses the Intel chip.
# usage: bash tools/nvidia_apps.sh                      shows the list
#        bash tools/nvidia_apps.sh add "Geekbench 7"    bash tools/nvidia_apps.sh remove "Geekbench 7"
[ "$(id -u)" != 0 ] || { echo "STOPPED: please run it without sudo"; exit 1; }
k=BladeNvidiaApps; a=(); f=$(mktemp) || exit 1; trap 'rm -f "$f"' EXIT
if defaults read -g $k >/dev/null 2>&1; then
  defaults export -g - 2>/dev/null > "$f"
  n=$(plutil -extract $k raw "$f" 2>/dev/null || echo 0); for ((i=0;i<n;i++)); do a+=("$(plutil -extract $k.$i raw "$f")"); done
fi
name=$(basename "${2:-}" .app)
case "${1:-}" in
"") ;;
add) [ -n "$name" ] || { echo "STOPPED: which application?"; exit 1; }
  [ -d "/Applications/$name.app" ] || [ -d "$HOME/Applications/$name.app" ] || [ -d "/System/Applications/$name.app" ] || echo "Note: I do not see $name.app in the Applications folder; check the spelling."
  for x in "${a[@]}"; do [ "$x" != "$name" ] || { echo "$name is on the list already."; exit 0; }; done; a+=("$name"); defaults write -g $k -array "${a[@]}";;
remove) b=(); for x in "${a[@]}"; do [ "$x" = "$name" ] || b+=("$x"); done; [ ${#b[@]} != ${#a[@]} ] || { echo "$name is not on the list."; exit 1; }
  a=("${b[@]}"); if [ ${#a[@]} = 0 ]; then defaults delete -g $k; else defaults write -g $k -array "${a[@]}"; fi;;
*) echo "STOPPED: unknown word $1"; exit 1;; esac
echo "Applications on the NVIDIA chip:"; [ ${#a[@]} != 0 ] || echo "  none"; for x in "${a[@]}"; do echo "  $x"; done
[ -z "${1:-}" ] || echo "Quit the application and open it again."

#!/bin/bash
# Prepares all ARM programs for the translator that is installed next (build/new-translator), so that the laptop need not do it after the restart.
# No sudo, changes nothing outside build/ready-set; tools/install_main.sh puts the set in place, and tools/translate_ahead.sh finds it by its name.
cd "$(dirname "$0")/.." || exit 1
lib="$PWD/build/new-translator"; hao=/usr/libexec/hao; umask 022
who="$( { cat "$hao" "$lib/libhao.dylib" "/Library/Application Support/hao/aot-apps" 2>/dev/null; sysctl -n kern.osversion; } | shasum -a 256 | cut -c1-64)"      # as in translate_ahead.sh
out="build/ready-set/aot.${who:0:16}"; mkdir -p "$out"; out="$PWD/$out"
for d in build/ready-set/aot.*; do [ "$PWD/$d" = "$out" ] || rm -rf "$d"; done          # sets for translators that were never installed
have() { find "$out" -name '*.aot' | wc -l | tr -d ' '; }
look() { local s="$1"; shift; : > "$out/.look"; touch "$out/.time"; DYLD_LIBRARY_PATH="$lib" "$hao" --aot --cache "$out" "$@" 2>&1 | tail -1; [ "${PIPESTATUS[0]}" -lt 128 ] || return 1
  echo "$who $(have)" > "$out/.look"; touch -r "$out/.time" "$out/.look"; mv -f "$out/.look" "$s"; rm -f "$out/.time"; }
look "$out/.ready-system" || exit 1
apps=(); shopt -s nullglob; for a in /Applications/* /Users/*/Applications/*; do [ -d "$a" ] && [ ! -L "$a" ] && apps+=("$a"); done
look "$out/.ready-apps" "${apps[@]}" || exit 1
touch "$out/.whole"; echo "$(have) programs ready in $out"

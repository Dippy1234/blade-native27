#!/bin/bash
# Runs inside macOS 27.3.1 as a background job of the system: translates ARM programs before they are started, so that they start fast.
# At every start-up: Apple's programs (after an update they are new ones) and the apps in Applications. Later: whenever Applications changes.
# What is ready already is skipped. Writes only to /Library/Apple/usr/lib/hao/aot, which every program may read, and its log. Installed by tools/ready_apps.sh.
hao="${BLADE_HAO:-/usr/libexec/hao}"; root="${BLADE_ROOT:-}"; out="$root/Library/Apple/usr/lib/hao/aot"
[ -x "$hao" ] || exit 0                                         # started without our kernel: nothing to do
set -f; umask 022; export PATH=/usr/bin:/bin:/usr/sbin:/sbin
mkdir -p "$out" && chmod 755 "$out" || exit 1
calm() {                                                        # an app that is still being copied: wait until its size stays the same
  local was=x now i
  for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30; do
    now="$(du -sk "$@" 2>/dev/null)"; [ "$now" != "$was" ] || return 0; was="$now"; sleep "${BLADE_WAIT:-10}"
  done
}
apps=(); set +f
for d in "$root/Applications" "$root"/Users/*/Applications; do [ -d "$d" ] && [ ! -L "$d" ] && apps+=("$d"); done
set -f
[ "${1:-}" = apps-only ] || "$hao" --aot --cache "$out"         # Apple's list, which comes with the translator
if [ ${#apps[@]} -gt 0 ]; then calm "${apps[@]}"; "$hao" --aot --cache "$out" "${apps[@]}"; fi
exit 0

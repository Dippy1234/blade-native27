#!/bin/bash
# Runs inside macOS 27.3.1 as a background job of the system: translates ARM programs before they are started, so that they start fast.
# At every start-up: Apple's programs (after an update they are new ones) and the apps in Applications. Later: whenever Applications changes.
# What was looked at and has not changed since is not read again: .ready-system and .ready-apps hold the time of the last look and which translator and macOS it was for.
# Writes only to /Library/Apple/usr/lib/hao/aot, which every program may read, and its log. Installed by tools/ready_apps.sh.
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
have() { find "$out" -name '*.aot' | wc -l | tr -d ' '; }
who="$( { cat "$hao" /usr/lib/hao/libhao.dylib "$root/Library/Application Support/hao/aot-apps" 2>/dev/null; sysctl -n kern.osversion; } | shasum -a 256 | cut -c1-64)"
swap() {                                                        # another translator than last time (the stick has its own): keep its files, take back ours if we have them
  local w= _ mine="$out.${who:0:16}" theirs d
  { read -r w _ < "$out/.ready-system"; } 2>/dev/null
  case "$w" in ""|"$who"|*[!0-9a-f]*) return;; esac
  [ ${#w} = 64 ] && [ ! -L "$out" ] || return
  theirs="$out.${w:0:16}"
  while IFS= read -r d; do [ "$d" = "$mine" ] || rm -rf "$d"; done < <(find "${out%/*}" -maxdepth 1 -type d -name 'aot.[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]')
  [ -d "$mine" ] || [ "$(df -k "$out" | awk 'END{print $4}')" -gt "${BLADE_ROOM:-41943040}" ] || return      # under 40 GB free: no second set, the files are made again
  mv "$out" "$theirs" || return
  if [ -d "$mine" ] && mv "$mine" "$out"; then echo "blade: this translator's prepared files are back"; else mkdir -p "$out" && chmod 755 "$out"; fi
}
ready() {                                                       # looked at by this translator, and none of the files has gone since
  local w n
  { read -r w n < "$1"; } 2>/dev/null || return 1
  [ "$w" = "$who" ] && [ "$(have)" -ge "${n:-0}" ] 2>/dev/null
}
look() {                                                        # look STAMP ARGUMENTS: the stamp's time is from before the look
  local s="$1" r t="$out/.look"; shift
  "$hao" --aot --cache "$out" "$@"; r=$?
  [ $r -lt 128 ] || { rm -f "$t"; return; }                     # stopped half way: again next time
  touch -r "$t" "$t.time"; echo "$who $(have)" > "$t"; touch -r "$t.time" "$t"; rm -f "$t.time"; mv -f "$t" "$s"
}
swap
[ "${1:-}" = apps-only ] || ready "$out/.ready-system" || { : > "$out/.look"; look "$out/.ready-system"; }      # Apple's list, which comes with the translator
old="$out/.ready-apps"; ready "$old" || old=
: > "$out/.look"                                                # its time: before the search below
apps=()
set +f; shopt -s nullglob
for d in "$root/Applications" "$root"/Users/*/Applications; do
  [ -d "$d" ] && [ ! -L "$d" ] || continue
  for a in "$d"/*; do                                           # only what is new or changed
    [ -d "$a" ] && [ ! -L "$a" ] || continue
    [ -n "$old" ] && [ -z "$(find "$a" -cnewer "$old" -print -quit 2>/dev/null)" ] || apps+=("$a")
  done
done
set -f
if [ ${#apps[@]} -gt 0 ]; then calm "${apps[@]}"; look "$out/.ready-apps" "${apps[@]}"; else rm -f "$out/.look"; fi
# Apps that bring .NET along (Rhino): their .NET files are compiled once, too. tools/dotnet_ahead.c looks at each file's time, so all apps are given to it.
net="$root/Library/Application Support/Blade/dotnet"; ready_net="$root/Library/Apple/usr/lib/hao/dotnet"
if [ -x "$net/dotnet_ahead" ] && [ -x "$net/crossgen2" ] && { [ ${#apps[@]} -gt 0 ] || [ ! -e "$ready_net/.done" ] || [ "$net/dotnet_ahead" -nt "$ready_net/.done" ]; }; then
  all=(); set +f; for a in "$root/Applications"/*.app; do [ -L "$a" ] || all+=("$a"); done; set -f
  mkdir -p "$ready_net" && chmod 755 "$ready_net" && [ ${#all[@]} -gt 0 ] && { "$net/dotnet_ahead" "$net/crossgen2" "$ready_net" "${all[@]}"; : > "$ready_net/.done"; }
fi
exit 0

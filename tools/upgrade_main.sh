#!/bin/bash
export DYLD_SHARED_CACHE_DIR=/System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld    # quiets "open() failed due to 2"
# Makes macOS 27.3.1 the laptop's system, with your files, apps and tools. Run it in 27.2.1 with the BLADE stick plugged in and other apps closed.
#   sudo bash tools/upgrade_main.sh            sudo bash tools/upgrade_main.sh --again    copies once more, over what is in 27.3.1 now
# 1. checks the stick; 2. copies from 27.2.1's Data volume into 27.3.1's; 3. compares every file; 4. tools/install_main.sh. 27.2.1 is only read
# and stays complete. Not copied: macOS's own settings, passwords (keychain) and Photos library in ~/Library and ~/Pictures: 27.3.1 has its own.
set -euo pipefail
stop() { echo; echo "STOPPED: $1"; exit 1; }
mode="${1:-}"; case "$mode" in ""|--again) ;; *) stop "unknown option $mode";; esac
root="$(cd "$(dirname "$0")/.." && pwd)"; test="${BLADE_TEST_UP:-}"; user=dippy
if [ -n "$test" ]; then old="$test/old"; new="$test/new"; install=(true); else
  [ "$(id -u)" -eq 0 ] || stop "run it with sudo"
  [ "$(sw_vers -buildVersion)" = 26B131 ] || stop "run it in macOS 27.2.1"
  install=(bash "$root/tools/install_main.sh"); old=/System/Volumes/Data
  info="$(diskutil info -plist "$(plutil -extract group raw -o - "$root/build/trial-26C91/trial.json")")"
  [ "$(plutil -extract VolumeName raw -o - - <<<"$info")" = "macOS 27.3.1 - Data" ] || stop "the 27.3.1 volume was not found"
  disk="$(plutil -extract DeviceIdentifier raw -o - - <<<"$info")"
  place() { mount | sed -n "s|^/dev/$disk on \(.*\) (apfs.*|\1|p" | head -1; }
  new="$(place)"; [ -n "$new" ] || { diskutil mount "$disk" >/dev/null; new="$(place)"; }
  case "$new" in /Volumes/*) ;; *) stop "the 27.3.1 volume is not open";; esac
  if mount | grep "^/dev/$disk on " | grep -q read-only; then stop "the 27.3.1 volume is open for reading only"; fi
fi
a="$old/Users/$user"; b="$new/Users/$user"; mark="$new/Library/Application Support/Blade/moved-in"
[ -d "$a" ] && [ -d "$b/Library" ] || stop "the user $user was not found in both systems"
[ "$(stat -f %u "$a")" = "$(stat -f %u "$b")" ] || stop "the user has another number in 27.3.1"
echo "== 1 of 4: the stick and the new kernel"
"${install[@]}" --check
if [ -e "$mark" ] && [ "$mode" != --again ]; then echo "== 2 and 3: your files were copied already"; else
  echo "== 2 of 4: copying your files (some minutes; leave the laptop alone)"
  list="$(mktemp -d /private/tmp/blade-up.XXXXXX)"; trap 'rm -rf "$list"' EXIT
  room=$(( $(df -k "$new" | awk 'NR==2{print $4}') / 1048576 )); need=$(( $(df -k "$old" | awk 'NR==2{print $3}') / 1048576 + 20 ))
  [ -n "$test" ] || [ "$room" -gt "$need" ] || stop "not enough room: $room GB free, $need GB needed"
  bad=0; : > "$list/pairs"
  copy() {                                                      # copy PATH: from the old system to the same place in the new one
    [ -e "$old/$1" ] || [ -L "$old/$1" ] || return 0
    echo "   $1"; mkdir -p "$new/$(dirname "$1")"
    if ditto "$old/$1" "$new/$1"; then printf '%s\0' "$1" >> "$list/pairs"; else echo "   PROBLEM: $1"; bad=1; fi
  }
  own() { [ -n "$test" ] || chown "$(stat -f %u:%g "$a")" "$1"; }
  [ ! -f "$b/.zsh_history" ] || [ -e "$b/.zsh_history.27.3.1" ] || cp -p "$b/.zsh_history" "$b/.zsh_history.27.3.1"
  while IFS= read -r -d '' p; do
    f="${p##*/}"
    case "$f" in
      Library|.Trash|.DS_Store|.CFUserTextEncoding|.skipbuddy|.cache) ;;
      Pictures|Music|Movies)                                    # only what 27.3.1 does not have, and never a Photos library
        while IFS= read -r -d '' q; do
          case "$q" in *.photoslibrary|*/.DS_Store|*/.localized) continue;; esac
          [ -e "$b/$f/${q##*/}" ] && [ "$mode" != --again ] || copy "Users/$user/$f/${q##*/}"
        done < <(find "$p" -mindepth 1 -maxdepth 1 -print0);;
      .ssh)                                                     # without the sockets of running programs
        mkdir -p "$b/.ssh"; chmod 700 "$b/.ssh"; own "$b/.ssh"
        while IFS= read -r -d '' q; do copy "Users/$user/.ssh/${q##*/}"; done < <(find "$p" -mindepth 1 -maxdepth 1 -type f -print0);;
      *) copy "Users/$user/$f";;
    esac
  done < <(find "$a" -mindepth 1 -maxdepth 1 -print0)
  for f in "Application Support/Antigravity" "Application Support/BetterDisplay" "Application Support/pro.betterdisplay.BetterDisplay" \
           Safari/Bookmarks.plist Safari/History.db Safari/History.db-wal Safari/History.db-shm; do
    case "$f" in Safari/History.db-*) [ -e "$a/Library/$f" ] || rm -f "$b/Library/$f";; esac
    copy "Users/$user/Library/$f"
  done
  [ ! -d "$b/Library/Safari" ] || own "$b/Library/Safari"
  while IFS= read -r -d '' p; do copy "Applications/${p##*/}"; done < <(find "$old/Applications" -mindepth 1 -maxdepth 1 -name '*.app' -type d -print0)
  copy Library/Developer/CommandLineTools
  sync
  echo "== 3 of 4: comparing every file"
  while IFS= read -r -d '' p; do
    case "$p" in "Users/$user/.claude"*|"Users/$user/.zsh"*|"Users/$user/.codex"|"Users/$user/.gemini"|*/Library/*) [ -e "$new/$p" ] || { echo "   MISSING: $p"; bad=1; }; continue;; esac   # these change while they are copied
    for side in old new; do
      (cd "${!side}" && find "$p" \( -type f -exec stat -f '%z %N' {} + \) -o \( -type l -exec stat -f 'link %Y %N' {} + \)) | LC_ALL=C sort > "$list/$side"
    done
    if ! LC_ALL=C comm -23 "$list/old" "$list/new" > "$list/diff" || [ -s "$list/diff" ]; then echo "   DIFFERENT: $p"; head -5 "$list/diff"; bad=1; fi
  done < "$list/pairs"
  [ "$bad" = 0 ] || stop "not everything was copied. The laptop still starts 27.2.1, and nothing in 27.2.1 was changed. Send Claude this text."
  mkdir -p "$(dirname "$mark")"; date > "$mark"; echo "   all the same"
fi
echo "== 4 of 4: the laptop's start-up"
"${install[@]}"
echo; echo "UPGRADED: take the stick out and restart. The laptop starts macOS 27.3.1 with your files. 27.2.1 is still complete and starts from the stick."

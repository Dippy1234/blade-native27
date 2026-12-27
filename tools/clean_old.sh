#!/bin/bash
# Old files of this project that nothing uses any more.   bash tools/clean_old.sh       only lists       bash tools/clean_old.sh --delete    deletes them
# Stays: the 10 newest kernel builds and the four that matter, the 5 newest backups of the laptop's start-up files, the 2 newest of the stick's and the very first one of each.
set -euo pipefail
cd "${BLADE_TEST:-$(cd "$(dirname "$0")/.." && pwd)}/build"
keep="eoka7cit t4hper5k ml0wpaog ryjvb06w"; staged="$(plutil -extract kernel raw -o - trial-26C91/trial.json)" || { echo "STOPPED: no staged kernel found"; exit 1; }
[ ! -e kernel-build.lock ] && ! pgrep -qf 'tools/root_mount.py' || { echo "STOPPED: a build is running"; exit 1; }
list=()
old() { while IFS= read -r d; do [ -d "$d" ] && [ ! -L "$d" ] && list+=("$d"); done; return 0; }
mounts() {                                                      # old kernel builds, and the copies of what was staged from them
  local n=0 d name
  while IFS= read -r d; do
    n=$((n + 1)); name="${d#surface-mount-}"
    [ $n -gt 10 ] && [ "$d" != "$staged" ] && [[ " $keep " != *" $name "* ]] || continue
    echo "$d"; [ ! -d "trial-26C91-$d" ] || echo "trial-26C91-$d"
  done < <(ls -td surface-mount-????????)
}
old < <(mounts)
old < <(ls -d main-backup-* | sort -r | tail -n +6 | sed '$d')
old < <(ls -d stick-backup-* | sort -r | tail -n +3 | sed '$d')
old < <(printf '%s\n' ready-new gl-plugin nv-broken before-screenmemory-20261221)
[ ${#list[@]} -gt 0 ] || { echo "Nothing old is left."; exit 0; }
for g in surface-mount trial main-backup stick-backup .; do
  part=(); for d in "${list[@]}"; do case "$d" in surface-mount-*) k=surface-mount;; trial-*) k=trial;; main-backup-*) k=main-backup;; stick-backup-*) k=stick-backup;; *) k=.;; esac; [ "$k" != "$g" ] || part+=("$d"); done
  [ ${#part[@]} -eq 0 ] || echo "$g: ${#part[@]} folders, $(du -scm "${part[@]}" | tail -1 | cut -f1) MB"
done
[ "${1:-}" = --delete ] || { echo "Only listed, nothing was deleted."; exit 0; }
rm -rf -- "${list[@]}"; echo "DONE: ${#list[@]} folders are gone."

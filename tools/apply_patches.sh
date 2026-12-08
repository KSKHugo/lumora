#!/bin/sh
# Lumora – wendet eigene Änderungen an einem Kern an: third_party/patches/<kern>/*.patch,
# in alphabetischer Reihenfolge. Die Kerne bleiben Submodule mit dem Stand von libretro;
# die Änderungen liegen nur hier im Lumora-Repo. Bereits angewendete Patches werden
# übersprungen, ein Patch, der weder passt noch schon angewendet ist, bricht den Build ab.
#   apply_patches.sh <kern-verzeichnis> <patch-verzeichnis>
set -e
src="$1"
dir="$2"
[ -d "$dir" ] || exit 0
dir=$(cd "$dir" && pwd)   # git -C liest Pfade relativ zum Kern
for p in "$dir"/*.patch; do
  [ -e "$p" ] || continue
  if git -C "$src" apply --reverse --check "$p" 2>/dev/null; then
    continue
  fi
  git -C "$src" apply "$p"
  echo "Lumora-Patch angewendet: $(basename "$p")"
done

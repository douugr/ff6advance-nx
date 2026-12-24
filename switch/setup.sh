#!/usr/bin/env bash
# After cloning: fetch the submodules and apply the changes this port needs in them.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
git submodule update --init --recursive
for m in snesrecomp recomp-ui; do
  p="$PWD/switch/patches/$m-switch.patch"
  if git -C "$m" apply --reverse --check "$p" 2>/dev/null; then echo "$m: already patched"
  else git -C "$m" apply "$p"; echo "$m: patched"; fi
done

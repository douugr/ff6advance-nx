#!/usr/bin/env bash
# Stage dist/SD_CARD/switch/FF6Advance from build-switch.
#   switch/package.sh [ROM]     with a ROM, copies it in as ff6adv.sfc
# The NRO holds code converted from the game: keep it, like the ROM, private.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/dist/SD_CARD/switch/FF6Advance"
mkdir -p "$OUT"
cp "$ROOT/build-switch/FF6Advance.nro" "$OUT/"
[ -d "$ROOT/build-switch/assets" ] && { mkdir -p "$OUT/assets"; cp -R "$ROOT/build-switch/assets/." "$OUT/assets/"; }
rm -rf "$OUT/assets/shaders"      # desktop OpenGL only
mkdir -p "$OUT/panels"          # side art is optional and not in the repository
for p in "$ROOT"/switch/panels/*.png; do if [ -f "$p" ]; then cp "$p" "$OUT/panels/"; fi; done
if [ -f "$ROOT/lang/ptbr.bin" ]; then mkdir -p "$OUT/lang"; cp "$ROOT/lang/ptbr.bin" "$OUT/lang/"; fi
if [ -n "${1:-}" ]; then
  want="$(sed -n 's/^expected_sha256 *= *//p' "$ROOT/rom_identity.txt")"
  got="$(shasum -a 256 "$1" | cut -d' ' -f1)"
  [ "$want" = "$got" ] || { echo "package.sh: $1 is not the v1.8 Regular ROM" >&2; exit 1; }
  cp "$1" "$OUT/ff6adv.sfc"
fi
find "$ROOT/dist" -type f -exec ls -la {} +

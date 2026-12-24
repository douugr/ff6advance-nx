#!/usr/bin/env bash
# Build build-switch/FF6Advance.nro with the devkitPro toolchain on this machine.
#   switch/build.sh [extra cmake options]      JOBS=n limits parallel compiles
# src/gen must already exist (tools/regen.sh with the romhack ROM).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
cd "$ROOT"
"$DEVKITPRO/portlibs/switch/bin/aarch64-none-elf-cmake" -S . -B build-switch -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DSNESRECOMP_BUILD_PROFILE=release \
  -DSNESRECOMP_SDL_BACKEND=SDL2 -DBUILD_TESTING=OFF "$@"
exec cmake --build build-switch --target FinalFantasyViSNESRecomp_nro -j "${JOBS:-6}" -- -k 0

#!/usr/bin/env bash
# Headless checks: opening plus every practice save slot of the romhack.
#   smoke.sh BUILD_DIR ROM PRACTICE_SAVES_DIR OUT_DIR [interp]
# "interp" forces the interpreter, to compare it with the compiled code.
set -u
B=$(cd "$1" && pwd); ROM=$2; PS=$3; OUT=$4; MODE=${5:-aot}
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
[ "$MODE" = interp ] && export SNESRECOMP_TIER2_CAPTURE=1
one(){ # name script [srm]
  local d="$OUT/$1"; mkdir -p "$d/app/saves" "$d/dump"
  cp -c "$B/FinalFantasyViSNESRecomp" "$d/app/" 2>/dev/null || cp "$B/FinalFantasyViSNESRecomp" "$d/app/"
  [ -n "${3:-}" ] && cp "$3" "$d/app/saves/save.srm"
  [ -n "${SMOKE_CONFIG:-}" ] && cp "$SMOKE_CONFIG" "$d/app/config.ini"
  printf '%s\n' "$2" > "$d/script.txt"
  (cd "$d/app" && SNESRECOMP_DUMP_DIR="$d/dump" perl -e 'alarm 170; exec @ARGV' ./FinalFantasyViSNESRecomp --no-launcher --rom "$ROM" --script "$d/script.txt" > "$d/log.txt" 2>&1); echo "$1 rc=$? $(grep -o 'script quit after [0-9]* frames' "$d/log.txt") $(grep -o '"native_dispatches":[0-9]*,"dispatch_misses":[0-9]*' "$d/log.txt")"
}
intro(){ echo "turbo on"; echo "wait 480"; echo "dump f480"; echo "wait 20"; echo "press start 4"; for i in $(seq 1 14); do echo "wait 996"; echo "dump f$((i*1000+500))"; echo "press a 4"; done; echo quit; }
slot(){ # n: Start leaves the title, A skips the clouds, then the save list opens
  echo "turbo on"; echo "wait 500"; echo "press start 4"; echo "wait 400"; echo "press a 6"; echo "wait 150"
  for ((i=1;i<$1;i++)); do echo "press down 6"; echo "wait 30"; done
  echo "dump list"; echo "press a 6"; echo "wait 120"; echo "dump confirm"; echo "press a 6"; echo "wait 400"; echo "dump field"
  for k in 1 2 3 4 5 6 7 8 9 10; do echo "press a 6"; echo "wait 240"; echo "dump s$k"; done; echo quit; }
export -f one slot intro
one intro "$(intro)" &
n=0; for f in "$PS"/*/*.srm; do n=$((n+1)); for s in 1 2 3; do one "set${n}_slot$s" "$(slot $s)" "$f" & done; wait; done

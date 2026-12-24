#!/usr/bin/env bash
# Multi-core drawing must equal the single-core picture and memory exactly.
#   switch/test_raster.sh BUILD_DIR ROM PRACTICE_SAVES_DIR OUT_DIR
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
export SMOKE_CONFIG="$PWD/switch/config.ini"
SNESRECOMP_RASTER_WORKERS=0 tools/advance/smoke.sh "$1" "$2" "$3" "$4/w0" >"$4-w0.txt"
SNESRECOMP_RASTER_WORKERS=2 tools/advance/smoke.sh "$1" "$2" "$3" "$4/w2" >"$4-w2.txt"
grep -ho '"split_fields":[0-9]*' "$4"/w2/*/log.txt | tr '\n' ' '; echo
python3 tools/advance/compare.py "$4/w0" "$4/w2"

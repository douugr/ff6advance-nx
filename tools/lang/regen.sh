#!/usr/bin/env bash
# regen.sh ROM: generate src/gen from the original ROM plus the dialogue loader.
set -euo pipefail
cd "$(dirname "$0")/../.."
T=$(mktemp -d); L=recomp/disassembly-layout.json
cp "$L" "$T/layout.json"
trap 'cp "$T/layout.json" "$L"; rm -rf "$T"' EXIT
python3 tools/lang/loader.py "$1" "$T/rom.sfc" "$T/layout.json" "$L"
bash tools/regen.sh --no-verify --rom "$T/rom.sfc"

# FFVI SNES Advance v1.8 support

How the v1.1 analysis inputs were moved to the romhack (all addresses differ
after relinking):

1. `map_roots.py` aligns the v1.1 functions with the romhack by opcode pattern.
2. `descend.py` walks calls with M/X tracking and finds the romhack's own functions.
3. `compose.py` filters those targets; roots go to `recomp/candidate-roots-*.toml`.
4. `make_layout.py` writes `recomp/disassembly-layout.json`. Without it only
   about 1% of the opening runs as compiled code.

`compose.py` and `descend.py` use the seed and output files kept in `../ff6adv-map`.

Build: `tools/gen_roots.py --done C0,C1,C2,C3,C5,D4,EE,F0,F4,F5,F6,FF --bank none`,
then `tools/regen.sh --rom <romhack>`, then CMake as in the main README.

Test: `smoke.sh BUILD ROM "Practice Saves" OUT`, and `compare.py OUT_A OUT_B`.

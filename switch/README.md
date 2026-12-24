# FFVI SNES Advance on Nintendo Switch

A homebrew NRO for Atmosphère: the shared desktop host with SDL2 (devkitPro
portlibs), drawing through SDL_Renderer. Private use only: the NRO contains
code converted from the game, and the framework and the MegaManX-NX pieces are
under PolyForm Noncommercial 1.0.0.

## Install

Copy `dist/SD_CARD/switch/FF6Advance` to `sd:/switch/`. The ROM sits beside the
NRO as `ff6adv.sfc` (v1.8 Regular, checked by SHA-256). Start it from the
Homebrew Menu opened over a game (hold R while launching the game): the applet
menu opened from the Album has too little memory.

## Controls

Same positions as the SNES pad: A confirm, B cancel, X menu, Y, L / R,
`-` Select, `+` Start. D-pad or left stick moves.

| Combination | Action |
| --- | --- |
| `-` and `+` together | options panel (everything below, rates, auto-save) |
| hold B | run on maps |
| hold ZR | fast-forward, 2x to 4x |
| `-` + R | save states |
| `-` + L | side art: next pair / off |
| `-` + left stick click | settings (restarts into them, then resumes) |
| both stick clicks | random encounters on / off |

## Files, all beside the NRO

`panels/*.png` (side art, 240x1080, `Panels = left-right` in `qol.ini`; not in the
repository, bring your own: `edgar celes cyan shadow relm terra`),
`dock-720p.txt` (optional, any content: keep 720p when docked),
`saves/auto.sav` (automatic save: map changes and leaving the game),
`config.ini`, `qol.ini` (`Widescreen = on` for the wide field view), `saves/save.srm`, `logs/`. `ff6adv-switch-err.log` has
a `[perf]` line every 600 frames: fps, `dropped` (screen refreshes without a new
frame) and milliseconds per stage.

## Performance

- The CPU runs in the system's fast-load mode (1785 MHz) while the game is
  open. A file named `stock-clock.txt` beside the NRO keeps the stock clock.
- Lines are drawn by three cores (`ppu_rasterSetWorkers`). Widescreen draws on
  one core, so it is slower.
- The runtime is built with -O3 and link-time optimization.

## Build

```bash
switch/build.sh
switch/package.sh ../roms/FFVI_SNES_Advance_v1.8_Regular.sfc
```

`switch/patches/` records the changes made inside the two submodules.

## Tests that run on the development machine

- `switch/test_raster.sh`: several cores draw the same pictures and leave the
  same memory as one.
- `switch/test_fs.c`: saving over an existing file on a card whose `rename`
  refuses to replace, as Horizon's does.

## Portuguese text

`lang/ptbr.bin` goes over the ROM in memory; `Language = pt-BR | en` in `qol.ini`,
or "Idioma" in the options panel, which follows it too (a change made in a menu, battle or dialogue takes
effect when it closes). The translated text is not in the repository; without it the
game and the panel are in English. Sources would be `lang/ptbr/*.txt`; compile them with
`tools/lang/build.py ROM lang/ptbr lang/ptbr.bin`. Character, place, spell, item
and monster names stay in English. `src/gen` must come from `tools/lang/regen.sh ROM`, which
adds the dialogue loader that reads text from the extra banks.

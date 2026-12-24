/*
 * Final Fantasy VI — desktop host shim.
 *
 * Identity and hooks, nothing else. The host itself is the framework's
 * (snesrecomp/runner/src/desktop/host_main.h): the pre-boot launcher, ROM
 * resolution and digest checks, config.ini and keybinds.ini, the window and
 * the SDL / OpenGL presenters, audio, gamepads, the in-game save-state
 * browser and rewind filmstrip, the OSD, the pacing clock, crash handlers and
 * the post-mortem report, mod packages, Generate & rebuild, and the netplay
 * barrier when the project is built with it. A fix there reaches this
 * project on a submodule pull; nothing in this file needs to change for it.
 *
 * This file used to BE the host -- a ~700-line copy made at scaffold time --
 * so every project scaffolded before a fix kept the bug. Two ports of the
 * same game, a week apart, had different hosts.
 *
 * Nothing here ever ships a ROM. The player supplies one; the host makes
 * that easy (launcher, then positional argument, then a copy beside the
 * executable, then the rom.cfg cache, then a file picker) and checks what it
 * is handed against the digests in rom_identity.txt.
 *
 * Grow this file only with what is specific to THIS title: a custom
 * presenter (prepare_frame / draw_frame), an SPC player, a pacing rule
 * (keep_pacing_debt), a Mods provider. See SnesDesktopHostGame for the
 * complete list of hooks and what each is for.
 */

#include <stdlib.h>

#include "host_main.h"
#include "snes/ppu.h"
#include "game_rtl.h"
#include "qol_encounters.h"
#include "qol_widescreen.h"
#include "qol_bezel.h"
#include "qol_panels.h"
#include "qol_menu.h"
#include "qol_play.h"
#include "qol_lang.h"
#include "snesrecomp_rom_identity.h"  /* generated from rom_identity.txt */
#ifdef __SWITCH__
#include "ff6_switch_config.h"        /* generated from switch/config.ini */
#endif

#ifndef __ANDROID__
#define SDL_MAIN_HANDLED 1
#endif
#include "desktop/sdl_compat.h"
#ifdef __ANDROID__
/* SDLActivity loads libmain.so and dlsyms its SDL_main. */
#define main SDL_main
#endif

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

/* Both QoL features hang off the same two host hooks, so the shim fans out
 * rather than one feature reaching into the other. */
static void AfterConfig(void)
{
    const char *workers = getenv("SNESRECOMP_RASTER_WORKERS");
#ifdef __SWITCH__
    ppu_rasterSetWorkers(workers ? atoi(workers) : 2);
#else
    if (workers) ppu_rasterSetWorkers(atoi(workers));
#endif
    QolAfterConfig();
    QolWidescreenAfterConfig();
    QolBezelAfterConfig();
    QolPanelsAfterConfig();
    QolPlayAfterConfig();
    QolLangAfterConfig();
}

static void BeforeFrame(void)
{
    QolLangBeforeFrame();
    QolBeforeFrame();
    QolWidescreenBeforeFrame();
    QolPanelsBeforeFrame();
    QolPlayBeforeFrame();
}

static void AfterFrame(const SnesDesktopHostFrameStats *stats)
{
    (void)stats;
    QolPlayAfterFrame();
}

static const SnesDesktopHostGame kGameHost = {
    .display_name        = "Final Fantasy VI",
    .window_title        = "Final Fantasy VI",
    .region              = SNESRECOMP_ROM_REGION,
    .rom_file            = SNESRECOMP_ROM_FILE,
    .expected_sha256_hex = SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex  = SNESRECOMP_ROM_EXPECTED_CRC32,
    .game_id             = SNESRECOMP_ROM_GAME_ID,
    .build_version       = SNES_GAME_VERSION,
    .game_info           = &kGameInfo,
    /* Quality of life: the encounter switch reads qol.ini and holds
     * $7E11DF bit 1 while the player has encounters off. */
    .after_config        = AfterConfig,
    .before_run_frame    = BeforeFrame,
    .after_run_frame     = AfterFrame,
    .on_shutdown         = QolPlayShutdown,
    .menu_poll_open      = QolMenuPollOpen,
    .menu_nav            = QolMenuNav,
    .menu_image          = QolMenuImage,
    /* Widescreen: default off, and when it is off this returns 256, so the
     * host never activates its wide path (see qol_widescreen.c). */
    .prepare_frame       = QolWidescreenPrepareFrame,
    /* Side panels: fills the widescreen margins instead of leaving
     * them black. Returns 0 (host copies the field as before) when the
     * frame is 256 wide, so 4:3 never enters this code. */
    .draw_frame          = QolBezelDrawFrame,
    /* Art beside the 4:3 picture, SDL presenter (the Switch's). */
    .sdl_draw_borders    = QolPanelsDraw,
    .native_widescreen   = 1,
    /* Shader presets: the launcher lists everything under
     * assets/shaders and the OpenGL presenter compiles the chain.
     * Paths beginning with '_' are hidden from the picker, which is
     * how the vendored RetroArch sources stay out of the list. */
    .shader_supported    = 1,
    .num_players         = 1,
    /* Rewind: the engine's ring has always been there, but it only
     * initialises for a host whose descriptor asks for it, so F12 did
     * nothing and the launcher showed no rewind rows. The ring keeps
     * whole-machine snapshots on a frame cadence (
     * `[Rewind]` in config.ini: Enabled / Depth / Interval). */
    .rewind_settings     = 1,
#ifdef __SWITCH__
    .in_game_launcher    = 1,
    .default_config_ini  = kSwitchConfig,
#endif
    /* Battery-backed SRAM shows the launcher's SAVES panel. Leave NULL for a
     * title without one. The path is exe-relative. */
    .sram_path           = "saves/save.srm",
};

#ifndef __ANDROID__
#undef main   /* desktop: keep plain main() even if SDL_main.h remapped it */
#endif
#ifdef __SWITCH__
/* switch/switch_main.c owns main() and calls this once the console is ready. */
#define main ff6_desktop_main
#endif
int main(int argc, char **argv)
{
    return snesrecomp_desktop_main(&kGameHost, argc, argv);
}

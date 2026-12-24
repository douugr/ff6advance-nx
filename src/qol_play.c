/* Final Fantasy VI — play conveniences. See qol_play.h. */
#include "qol_play.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "snes/snes.h"
#include "snes/cart.h"
#include "config.h"
#include "host_main.h"
#include "qol_ini.h"
#include "qol_widescreen.h"
#include "snes_osd.h"
#include "desktop/sdl_compat.h"

#define STATE_CAP (4u << 20)

static int s_dash = 1, s_fast = 3, s_auto = 1;
static int s_rate[QOL_RATES] = {1, 1, 1};
static const char *const kRateKey[QOL_RATES] = {"ExpRate", "MagicRate", "GilRate"};

static uint8_t *Wram(void) { return g_snes ? g_snes->ram : NULL; }

/* ── settings ───────────────────────────────────────────────────────────── */

static int IniInt(const char *key, int def)
{
  char v[64];
  if (!QolIniGet(key, v, sizeof v) || !v[0]) return def;
  if (!strcmp(v, "on")) return 1;
  if (!strcmp(v, "off")) return 0;
  return atoi(v);
}
static void IniSetInt(const char *key, int v)
{
  char t[16];
  snprintf(t, sizeof t, "%d", v);
  QolIniSet(key, t);
}
static int ValidRate(int n) { return n == 2 || n == 4 || n == 8 ? n : 1; }

int  QolDash(void) { return s_dash; }
void QolSetDash(int on) { s_dash = !!on; QolIniSet("Dash", s_dash ? "on" : "off"); }
int  QolFastForward(void) { return s_fast; }
void QolSetFastForward(int n)
{
  s_fast = n >= 2 && n <= 4 ? n : 0;
  IniSetInt("FastForward", s_fast);
}
int  QolRate(int which) { return s_rate[which]; }
void QolSetRate(int which, int times)
{
  s_rate[which] = ValidRate(times);
  IniSetInt(kRateKey[which], s_rate[which]);
}
int  QolAutoSave(void) { return s_auto; }
void QolSetAutoSave(int on) { s_auto = !!on; QolIniSet("AutoSave", s_auto ? "on" : "off"); }

void QolPlayAfterConfig(void)
{
  s_dash = IniInt("Dash", 1) != 0;
  s_fast = IniInt("FastForward", 3);
  if (s_fast < 2 || s_fast > 4) s_fast = 0;
  s_auto = IniInt("AutoSave", 1) != 0;
  for (int i = 0; i < QOL_RATES; i++) s_rate[i] = ValidRate(IniInt(kRateKey[i], 1));
  fprintf(stderr, "[qol] dash=%d fast=%dx exp=%dx magic=%dx gil=%dx autosave=%d\n",
          s_dash, s_fast, s_rate[0], s_rate[1], s_rate[2], s_auto);
}

/* ── dash ───────────────────────────────────────────────────────────────────
 * C0/4E21 picks the step speed when the player starts a step: 3 with bit 5 of
 * $11DF (Sprint Shoes), else 2, and never where the map forbids running. The
 * bit is lent for the length of one frame, so no save state ever holds it.
 * $07 is the game's own mapped pad, high byte: bit 7 is Cancel. */
#define RELIC_FIELD 0x11DFu
#define SPRINT_BIT  0x20u
static int s_lent;

static void DashBegin(uint8_t *w)
{
  s_lent = s_dash && w[0x1503] == 0xC0 && (w[0x07] & 0x80) &&
           !(w[RELIC_FIELD] & SPRINT_BIT);
  if (s_lent) w[RELIC_FIELD] |= SPRINT_BIT;
}
static void DashEnd(uint8_t *w)
{
  if (s_lent) w[RELIC_FIELD] &= (uint8_t)~SPRINT_BIT;
  s_lent = 0;
}

/* ── reward rates ───────────────────────────────────────────────────────────
 * The battle reads each monster's experience and gil from its 32-byte record
 * ($F8:0000, +12 and +14; C2/2CA8) and the magic points from a byte per
 * formation ($DF:B400; C2/5D9D). The ROM image in memory gets the multiplied
 * values, always computed from a copy of the original ones, so what the game
 * announces is what it gives. Records 384..415 are blank and those past 451
 * are not monsters. A battle already loaded keeps its experience and gil. */
#define MONSTERS 0x380000u
#define FORMATION_MP 0x1FB400u
static uint8_t s_orig[452 * 4], s_orig_mp[512];
static const uint8_t *s_patched_rom;
static int s_applied[QOL_RATES];

static void Scale16(uint8_t *p, const uint8_t *o, int times)
{
  uint32_t v = (uint32_t)(o[0] | o[1] << 8) * (uint32_t)times;
  if (v > 65535) v = 65535;
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
}

static void ApplyRates(void)
{
  uint8_t *rom = g_snes && g_snes->cart ? g_snes->cart->rom : NULL;
  if (!rom || g_snes->cart->romSize < 0x400000) return;
  if (rom != s_patched_rom) {
    for (int i = 0; i < 452; i++) memcpy(s_orig + i * 4, rom + MONSTERS + i * 32 + 12, 4);
    memcpy(s_orig_mp, rom + FORMATION_MP, sizeof s_orig_mp);
    s_patched_rom = rom;
    for (int i = 0; i < QOL_RATES; i++) s_applied[i] = 1;
  }
  if (!memcmp(s_applied, s_rate, sizeof s_rate)) return;
  memcpy(s_applied, s_rate, sizeof s_rate);
  for (int i = 0; i < 452; i++) {
    if (i >= 384 && i < 416) continue;
    uint8_t *m = rom + MONSTERS + i * 32 + 12;
    Scale16(m, s_orig + i * 4, s_rate[QOL_EXP]);
    Scale16(m + 2, s_orig + i * 4 + 2, s_rate[QOL_GIL]);
  }
  for (int i = 0; i < 512; i++) {
    const int v = s_orig_mp[i] * s_rate[QOL_MAGIC];
    rom[FORMATION_MP + i] = (uint8_t)(v > 255 ? 255 : v);
  }
}

/* ── automatic save ─────────────────────────────────────────────────────────
 * Written after a map change has settled. Steps ($1866) must have grown by
 * ones since the last write: only a player walking does that, so neither the
 * title's demo, a freshly loaded file nor the return to the last save after a
 * lost battle (the count jumps back) replaces the save. */
static uint32_t s_steps, s_walked;
static int s_map = -1, s_settle;
static uint32_t s_last_write_ms;
static uint8_t *s_buf;
static size_t s_len;
static SDL_Thread *s_writer;

static void AutoPath(char *out, size_t cap) { snprintf(out, cap, "saves/auto.sav"); }

static int SDLCALL WriteAuto(void *unused)
{
  (void)unused;
  char path[64];
  AutoPath(path, sizeof path);
  FILE *f = fopen("saves/auto.tmp", "wb");
  int ok = f && fwrite(s_buf, 1, s_len, f) == s_len;
  if (f && fclose(f)) ok = 0;
#ifdef _WIN32
  if (ok) remove(path);
#endif
  if (ok) ok = rename("saves/auto.tmp", path) == 0;
  fprintf(stderr, "[qol] autosave %s (%u bytes)\n", ok ? "written" : "FAILED", (unsigned)s_len);
  return 0;
}
static void WaitWriter(void)
{
  if (s_writer) SDL_WaitThread(s_writer, NULL);
  s_writer = NULL;
}
static void StartAuto(int wait)
{
  WaitWriter();
  if (!s_buf && !(s_buf = malloc(STATE_CAP))) return;
  RtlEnsureSaveDir();
  s_len = RtlSaveSnapshotToMemory(s_buf, STATE_CAP);
  if (!s_len || s_len > STATE_CAP) { fprintf(stderr, "[qol] autosave: no snapshot\n"); return; }
  s_walked = 0;
  s_last_write_ms = (uint32_t)SDL_GetTicks();
  if (!wait) s_writer = SDL_CreateThread(WriteAuto, "autosave", NULL);
  if (!s_writer) WriteAuto(NULL);
}

static int OnMap(const uint8_t *w) { return w[0x1503] == 0xC0 || w[0x1503] == 0xEE; }

static void AutoTick(const uint8_t *w)
{
  const uint32_t steps = w[0x1866] | (uint32_t)w[0x1867] << 8 | (uint32_t)w[0x1868] << 16;
  if (steps == s_steps + 1) s_walked++;
  else if (steps != s_steps) s_walked = 0;
  s_steps = steps;
  if (!OnMap(w)) { s_settle = 0; return; }
  const int map = (w[0x1F64] | w[0x1F65] << 8) & 0x1FF;
  if (map != s_map) {
    s_settle = s_map >= 0 && s_walked;
    s_map = map;
    return;
  }
  if (s_settle && s_settle < 60) { s_settle++; return; }
  if (!s_settle || !s_auto) return;
  if (s_last_write_ms && (uint32_t)SDL_GetTicks() - s_last_write_ms < 20000) return;
  s_settle = 0;
  StartAuto(0);
}

int QolAutoSaveAge(void)
{
  char path[64];
  struct stat st;
  AutoPath(path, sizeof path);
  if (stat(path, &st) != 0 || st.st_size <= 0) return -1;
  const double m = difftime(time(NULL), st.st_mtime) / 60;
  return m < 0 ? 0 : m > 99999 ? 99999 : (int)m;
}

int QolAutoSaveLoad(void)
{
  char path[64];
  WaitWriter();
  AutoPath(path, sizeof path);
  FILE *f = fopen(path, "rb");
  uint8_t *data = malloc(STATE_CAP);
  size_t n = f && data ? fread(data, 1, STATE_CAP, f) : 0;
  if (f) fclose(f);
  const int ok = n > 0 && RtlLoadSnapshotFromMemory(data, n);   /* BatteryAfterLoad follows */
  free(data);
  if (ok) { s_walked = 0; s_map = -1; s_settle = 0; }
  fprintf(stderr, "[qol] autosave load %s\n", ok ? "ok" : "FAILED");
  return ok;
}

/* ── the game's own saves ───────────────────────────────────────────────────
 * The host writes the battery file when the game is left through its menu, but
 * closing it from the console's HOME menu ends the process at once. So it is
 * also written half a second after the game last changed a save. s_batt is the
 * battery as the last frame left it: a difference found before a frame comes
 * from a loaded state, which may only fill slots that hold no save. */
enum { BATTERY = 0x2000, SLOTS = 3, SLOT_SIZE = 0xA00, SLOT_SUM = 0x9FE,
       LAST_SLOT = 0x1FF0, MAGIC = 0x1FF8, WRITE_DELAY = 30, RETRY_DELAY = 600 };
static uint8_t s_batt[BATTERY], s_batt_out[BATTERY];
static int s_batt_known, s_batt_due;
static SDL_Thread *s_batt_writer;
static SDL_atomic_t s_batt_failed;

static int HasMagic(const uint8_t *b)
{
  for (int i = MAGIC; i < BATTERY; i += 2) if (b[i] != 0x1B || b[i + 1] != 0xE4) return 0;
  return 1;
}
static int SlotUsed(const uint8_t *b, int slot)
{
  const uint8_t *p = b + slot * SLOT_SIZE;
  uint16_t sum = 0;
  for (int i = 0; i < SLOT_SUM; i++) sum = (uint16_t)(sum + p[i]);
  return sum && HasMagic(b) && sum == (p[SLOT_SUM] | p[SLOT_SUM + 1] << 8);
}
/* $307FF1 is a random seed that every menu changes: not worth a write. */
static int SavesDiffer(const uint8_t *a, const uint8_t *b)
{
  return memcmp(a, b, LAST_SLOT + 1) != 0 || memcmp(a + MAGIC, b + MAGIC, BATTERY - MAGIC) != 0;
}

static int SDLCALL WriteBattery(void *unused)
{
  (void)unused;
  char path[128];
  RtlSramFilePath(path, sizeof path);
  const int ok = RtlWriteSramImage(path, s_batt_out, BATTERY);
  if (!ok) SDL_AtomicSet(&s_batt_failed, 1);
  fprintf(stderr, "[qol] game save %s\n", ok ? "written" : "FAILED");
  return 0;
}
static void WaitBattery(void)
{
  if (s_batt_writer) SDL_WaitThread(s_batt_writer, NULL);
  s_batt_writer = NULL;
}

static void BatteryAfterLoad(void)
{
  if (!g_sram || g_sram_size != BATTERY) return;
  if (!s_batt_known) { memcpy(s_batt, g_sram, BATTERY); s_batt_known = 1; return; }
  if (!SavesDiffer(s_batt, g_sram)) return;
  int used = 0, kept = 0;
  for (int i = 0; i < SLOTS; i++) used += SlotUsed(s_batt, i);
  if (used) {
    for (int i = 0; i < SLOTS; i++) {
      if (!SlotUsed(s_batt, i) && SlotUsed(g_sram, i)) continue;
      memcpy(g_sram + i * SLOT_SIZE, s_batt + i * SLOT_SIZE, SLOT_SIZE);
      kept++;
    }
    memcpy(g_sram + SLOTS * SLOT_SIZE, s_batt + SLOTS * SLOT_SIZE, BATTERY - SLOTS * SLOT_SIZE);
  }
  if (SavesDiffer(s_batt, g_sram)) s_batt_due = WRITE_DELAY;
  memcpy(s_batt, g_sram, BATTERY);
  fprintf(stderr, "[qol] state loaded: %d game save slots kept\n", kept);
}

static void BatteryAfterFrame(void)
{
  if (!s_batt_known) return;
  if (memcmp(s_batt, g_sram, BATTERY) != 0) {
    if (SavesDiffer(s_batt, g_sram)) s_batt_due = WRITE_DELAY;
    memcpy(s_batt, g_sram, BATTERY);
  }
  if (SDL_AtomicSet(&s_batt_failed, 0) && !s_batt_due) s_batt_due = RETRY_DELAY;
  if (!s_batt_due || --s_batt_due) return;
  WaitBattery();
  RtlEnsureSaveDir();
  memcpy(s_batt_out, s_batt, BATTERY);
  s_batt_writer = SDL_CreateThread(WriteBattery, "gamesave", NULL);
  if (!s_batt_writer) WriteBattery(NULL);
}

/* ── frame hooks ────────────────────────────────────────────────────────── */

void QolPlayBeforeFrame(void)
{
  uint8_t *w = Wram();
  BatteryAfterLoad();
  ApplyRates();
  const int zr = (snesrecomp_desktop_pad_held() >> kGamepadBtn_R2) & 1;
  snesrecomp_desktop_set_fast_forward(s_fast && zr ? s_fast : 0);
  if (!w) return;
  AutoTick(w);
  DashBegin(w);
}

void QolPlayAfterFrame(void)
{
  uint8_t *w = Wram();
  if (w) DashEnd(w);
  BatteryAfterFrame();
}

void QolPlayShutdown(void)
{
  const uint8_t *w = Wram();
  if (w && s_auto && s_walked && OnMap(w)) StartAuto(1);
  WaitWriter();
  WaitBattery();   /* the host writes the final one next */
  free(s_buf);
  s_buf = NULL;
}

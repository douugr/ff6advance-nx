/* Final Fantasy VI — game text language. See qol_lang.h. */
#include "qol_lang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "snes/cart.h"
#include "snes/snes.h"
#include "qol_ini.h"

/* The generated C was made with this loader (tools/lang/loader.py), so it goes
 * into the ROM image in every language: it reads the bank of a dialogue from a
 * word table at FC:0000 instead of knowing only CD and CE. */
enum { LOADER_AT = 0xD6BC, BANK_TABLE = 0x3C0000, DIALOGUES = 3084, SECOND_BANK = 0xCE600 };
static const uint8_t kOld[] = {
  0xa9,0xcd,0x85,0xcb,0xc2,0x20,0xa5,0xd0,0x0a,0xaa,0xbf,0x02,0xe6,0xcc,0x85,0xc9,0xa5,0xd0,0xcf,
  0x00,0xe6,0xcc,0x90,0x05,0x7b,0xe2,0x20,0xe6,0xcb,0x7b,0xe2,0x20,0xa9,0x01,0x8d,0x68,0x05,0x60 };
static const uint8_t kLoader[sizeof kOld] = {
  0xc2,0x20,0xa5,0xd0,0x0a,0xaa,0xbf,0x02,0xe6,0xcc,0x85,0xc9,0xbf,0x00,0x00,0xfc,0xe2,0x20,0x85,
  0xcb,0x7b,0xe2,0x20,0xa9,0x01,0x8d,0x68,0x05,0x60,0xea,0xea,0xea,0xea,0xea,0xea,0xea,0xea,0xea };

static int s_want = 1, s_now;
static const uint8_t *s_rom;
static uint8_t *s_file, *s_saved;
static size_t s_size;
static int s_loaded;

static uint32_t U32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* Reads and checks the file once; s_saved mirrors it with the original bytes. */
static void Load(void)
{
  if (s_loaded) return;
  s_loaded = 1;
  char path[1024];
  QolIniPath(path, sizeof path);
  char *slash = strrchr(path, '/');
#ifdef _WIN32
  char *back = strrchr(path, '\\');
  if (back && (!slash || back > slash)) slash = back;
#endif
  const size_t dir = slash ? (size_t)(slash - path) + 1 : 0;
  snprintf(path + dir, sizeof path - dir, "lang/ptbr.bin");
  FILE *f = fopen(path, "rb");
  if (!f) { fprintf(stderr, "[qol] language: no %s\n", path); return; }
  fseek(f, 0, SEEK_END);
  const long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n > 8 && n < 0x400000) {
    s_file = malloc((size_t)n);
    s_saved = malloc((size_t)n);
    if (s_file && s_saved && fread(s_file, 1, (size_t)n, f) == (size_t)n) s_size = (size_t)n;
  }
  fclose(f);
  size_t at = 8;
  int ok = s_size && memcmp(s_file, "FF6L", 4) == 0;
  for (uint32_t i = ok ? U32(s_file + 4) : 0; ok && i > 0; i--) {
    ok = at + 8 <= s_size;
    if (!ok) break;
    const uint32_t to = U32(s_file + at), len = U32(s_file + at + 4);
    ok = len <= s_size - at - 8 && to < 0x400000 && len <= 0x400000 - to;
    at += 8 + (size_t)len;
  }
  if (ok && at == s_size) return;
  fprintf(stderr, "[qol] language: %s is damaged\n", path);
  free(s_file); free(s_saved);
  s_file = s_saved = NULL;
}

static void Pieces(uint8_t *rom, int step)   /* 0 = keep originals, 1 = apply, 2 = undo */
{
  size_t at = 8;
  for (uint32_t i = U32(s_file + 4); i > 0; i--) {
    const uint32_t to = U32(s_file + at), len = U32(s_file + at + 4);
    at += 8;
    if (step == 0) memcpy(s_saved + at, rom + to, len);
    else memcpy(rom + to, (step == 1 ? s_file : s_saved) + at, len);
    at += len;
  }
}

void QolLangAfterConfig(void)
{
  char v[32];
  s_want = !(QolIniGet("Language", v, sizeof v) && (v[0] == 'e' || v[0] == 'E'));
}

void QolLangBeforeFrame(void)
{
  uint8_t *rom = g_snes && g_snes->cart ? g_snes->cart->rom : NULL;
  if (!rom || g_snes->cart->romSize < 0x400000) return;
  const int first = rom != s_rom;
  if (first) {
    if (memcmp(rom + LOADER_AT, kOld, sizeof kOld) != 0) return;
    memcpy(rom + LOADER_AT, kLoader, sizeof kLoader);
    const int second = rom[SECOND_BANK] | rom[SECOND_BANK + 1] << 8;
    for (int i = 0; i < DIALOGUES; i++) {
      rom[BANK_TABLE + i * 2] = i < second ? 0xCD : 0xCE;
      rom[BANK_TABLE + i * 2 + 1] = 0;
    }
    Load();
    if (s_file) Pieces(rom, 0);
    s_rom = rom;
    s_now = 0;
  }
  if (!s_file || s_want == s_now) return;
  /* $1503 is the bank that owns interrupts: C0 field, C1 battle, C3 menu. Battle
   * text is read letter by letter, and the menu has its font already loaded. */
  const uint8_t owner = g_ram[0x1503];
  if (!first && (owner == 0xC1 || owner == 0xC3 || (owner == 0xC0 && g_ram[0x568]))) return;
  Pieces(rom, s_want ? 1 : 2);
  s_now = s_want;
  fprintf(stderr, "[qol] language=%s\n", s_now ? "pt-BR" : "en");
}

int QolLangPortuguese(void) { return s_want; }
int QolLangAvailable(void) { return s_file != NULL; }

void QolLangSet(int portuguese)
{
  s_want = portuguese != 0;
  QolIniSet("Language", s_want ? "pt-BR" : "en");
}

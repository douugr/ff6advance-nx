/* Final Fantasy VI — in-game options panel. See qol_menu.h. */
#include "qol_menu.h"

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "host_main.h"
#include "host_api.h"
#include "qol_encounters.h"
#include "qol_lang.h"
#include "qol_panels.h"
#include "qol_play.h"
#include "qol_widescreen.h"
#include "snes_osd.h"
#include "snes_overlay_draw.h"
#include "desktop/sdl_compat.h"

enum { W = 512, H = 448, ROW_H = 26, ROW_Y = 52 };

enum {
  R_LANG, R_ENCOUNTERS, R_DASH, R_FAST, R_EXP, R_MAGIC, R_GIL, R_AUTOSAVE,
  R_PANELS, R_WIDE, R_SMOOTH, R_LOAD, R_COUNT
};
/* [0] English, [1] Portuguese: the panel follows the language chosen in it. */
static const struct { const char *label, *help1, *help2; } kRows[2][R_COUNT] = {{
  {"LANGUAGE", "LANGUAGE OF THE GAME TEXT AND THIS PANEL.", "THE GAME CHANGES AT THE NEXT DIALOGUE."},
  {"ENCOUNTERS", "RANDOM BATTLES ON THE MAP.", "STORY BATTLES STILL HAPPEN."},
  {"RUN WITH B", "HOLD B TO RUN, WITHOUT NEEDING", "THE SPRINT SHOES RELIC."},
  {"FAST-FORWARD (ZR)", "HOLD ZR TO SPEED UP THE GAME.", "THE LIMIT DEPENDS ON THE SCENE."},
  {"EXPERIENCE", "MULTIPLIES EXPERIENCE FROM BATTLES.", "APPLIES FROM THE NEXT BATTLE."},
  {"MAGIC POINTS", "MULTIPLIES MAGIC POINTS,", "TO LEARN SPELLS FASTER."},
  {"GIL", "MULTIPLIES MONEY FROM BATTLES.", "APPLIES FROM THE NEXT BATTLE."},
  {"AUTO-SAVE", "SAVES ON MAP CHANGES AND WHEN LEAVING,", "SEPARATE FROM YOUR OWN SAVES."},
  {"SIDE ART", "ART IN THE BARS BESIDE THE GAME.", ""},
  {"WIDESCREEN", "WIDER MAP. MAY RUN SLOWER.", "HIDES THE SIDE ART."},
  {"SMOOTH IMAGE", "MAKES THE PIXELS LESS SHARP.", ""},
  {"LOAD AUTO-SAVE", "GOES BACK TO THE LAST AUTOMATIC SAVE.", "WHAT YOU DID AFTER IT IS LOST."},
}, {
  {"IDIOMA", "IDIOMA DO JOGO E DESTE PAINEL.", "O JOGO MUDA NA PRÓXIMA FALA."},
  {"ENCONTROS", "BATALHAS ALEATÓRIAS NO MAPA.", "AS BATALHAS DA HISTÓRIA CONTINUAM."},
  {"CORRER COM B", "SEGURE B PARA CORRER, SEM PRECISAR", "DA RELÍQUIA SPRINT SHOES."},
  {"ACELERAR COM ZR", "SEGURE ZR PARA ACELERAR O JOGO.", "O LIMITE DEPENDE DA CENA."},
  {"EXPERIÊNCIA", "MULTIPLICA A EXPERIÊNCIA DAS BATALHAS.", "VALE A PARTIR DA PRÓXIMA BATALHA."},
  {"PONTOS DE MAGIA", "MULTIPLICA OS PONTOS DE MAGIA,", "PARA APRENDER FEITIÇOS MAIS RÁPIDO."},
  {"GIL", "MULTIPLICA O DINHEIRO DAS BATALHAS.", "VALE A PARTIR DA PRÓXIMA BATALHA."},
  {"AUTO-SAVE", "GRAVA AO TROCAR DE MAPA E AO SAIR,", "SEPARADO DOS SEUS SAVES."},
  {"MOLDURAS", "ARTE NAS FAIXAS AO LADO DO JOGO.", ""},
  {"WIDESCREEN", "MAPA MAIS LARGO. PODE FICAR MAIS LENTO.", "ESCONDE AS MOLDURAS."},
  {"SUAVIZAR IMAGEM", "DEIXA OS PIXELS MENOS MARCADOS.", ""},
  {"VOLTAR AO AUTO-SAVE", "VOLTA AO ÚLTIMO PONTO GRAVADO SOZINHO.", "O QUE VOCÊ FEZ DEPOIS DELE SE PERDE."},
}};

static uint32_t s_px[W * H];
static int s_open, s_sel, s_dirty, s_confirm, s_chord_was, s_key_was;
static uint32_t s_prev, s_dir, s_since, s_last;

/* ── text: the shared 8x8 capitals plus Portuguese accents ──────────────── */

static int Length(const char *s)
{
  int n = 0;
  for (; *s; s++) n += ((unsigned char)*s & 0xC0) != 0x80;
  return n;
}
static void Dot(int x, int y, uint32_t c, int k) { snes_ovl_fill_rect(s_px, W, H, x, y, k, k, c); }
static void Text(int x, int y, const char *s, uint32_t c, int k)
{
  for (; *s; s++, x += 8 * k) {
    unsigned char ch = (unsigned char)*s;
    if (ch != 0xC3 || !s[1]) { snes_ovl_draw_char(s_px, W, H, x, y, (char)ch, c, k); continue; }
    const unsigned char u = (unsigned char)*++s;   /* U+00C0 | (u & 3F) */
    const int i = u - 0x80;
    char base = i <= 3 ? 'A' : i == 7 ? 'C' : i >= 8 && i <= 0xA ? 'E' : i == 0xD ? 'I'
              : i >= 0x12 && i <= 0x15 ? 'O' : 'U';
    snes_ovl_draw_char(s_px, W, H, x, y, base, c, k);
    const int top = y - 3 * k;
    if (i == 7) { Dot(x + 4 * k, y + 7 * k, c, k); Dot(x + 3 * k, y + 8 * k, c, k); }
    else if (i == 0) { Dot(x + 2 * k, top, c, k); Dot(x + 3 * k, top + k, c, k); }
    else if (i == 1 || i == 9 || i == 0xD || i == 0x13 || i == 0x1A) {
      Dot(x + 4 * k, top, c, k); Dot(x + 3 * k, top + k, c, k);
    } else if (i == 2 || i == 0xA || i == 0x14) {
      Dot(x + 3 * k, top, c, k); Dot(x + 2 * k, top + k, c, k); Dot(x + 4 * k, top + k, c, k);
    } else if (i == 3 || i == 0x15) {
      Dot(x + k, top + k, c, k); Dot(x + 2 * k, top, c, k); Dot(x + 3 * k, top + k, c, k);
      Dot(x + 4 * k, top, c, k);
    }
  }
}

/* Without the translation file the game is in English, whatever qol.ini says. */
static int Pt(void) { return QolLangAvailable() && QolLangPortuguese(); }
static const char *Tr(const char *en, const char *pt) { return Pt() ? pt : en; }

/* ── rows ───────────────────────────────────────────────────────────────── */

static const char *OnOff(int on) { return on ? Tr("ON", "LIGADO") : Tr("OFF", "DESLIGADO"); }

static void Value(int row, char *out, size_t cap)
{
  int n;
  switch (row) {
    case R_LANG:
      snprintf(out, cap, "%s", !QolLangAvailable() ? "ENGLISH (NO FILE)" : Tr("ENGLISH", "PORTUGUÊS"));
      break;
    case R_ENCOUNTERS: snprintf(out, cap, "%s", OnOff(!QolEncountersDisabled())); break;
    case R_DASH:       snprintf(out, cap, "%s", OnOff(QolDash())); break;
    case R_FAST:
      if ((n = QolFastForward()) != 0) snprintf(out, cap, "%dX", n);
      else snprintf(out, cap, "%s", OnOff(0));
      break;
    case R_EXP: case R_MAGIC: case R_GIL: snprintf(out, cap, "%dX", QolRate(row - R_EXP)); break;
    case R_AUTOSAVE:   snprintf(out, cap, "%s", OnOff(QolAutoSave())); break;
    case R_PANELS: {
      const char *pair = QolPanelsLabel(Tr("AND", "E"));
      snprintf(out, cap, "%s", pair ? pair : OnOff(0));
      break;
    }
    case R_WIDE:       snprintf(out, cap, "%s", OnOff(QolWidescreenEnabled())); break;
    case R_SMOOTH:     snprintf(out, cap, "%s", OnOff(snesrecomp_get_linear_filter())); break;
    default:
      n = QolAutoSaveAge();
      if (s_confirm) snprintf(out, cap, "%s", Tr("A = YES", "A = SIM"));
      else if (n < 0) snprintf(out, cap, "%s", Tr("EMPTY", "VAZIO"));
      else if (n < 1) snprintf(out, cap, "%s", Tr("NOW", "AGORA"));
      else if (n < 120) snprintf(out, cap, "%d MIN", n);
      else if (n < 2880) snprintf(out, cap, "%d H", n / 60);
      else snprintf(out, cap, "%d %s", n / 1440, Tr("DAYS", "DIAS"));
  }
}

static int Step(const int *list, int count, int now, int d)
{
  int i = 0;
  while (i < count && list[i] != now) i++;
  if (i >= count) i = 0;
  return list[(i + d + count) % count];
}

static void Change(int row, int d)
{
  static const int kFast[] = {0, 2, 3, 4}, kRate[] = {1, 2, 4, 8};
  switch (row) {
    case R_LANG:       if (QolLangAvailable()) QolLangSet(!QolLangPortuguese()); break;
    case R_ENCOUNTERS: QolEncountersSet(QolEncountersDisabled()); break;
    case R_DASH:       QolSetDash(!QolDash()); break;
    case R_FAST:       QolSetFastForward(Step(kFast, 4, QolFastForward(), d)); break;
    case R_EXP: case R_MAGIC: case R_GIL:
      QolSetRate(row - R_EXP, Step(kRate, 4, QolRate(row - R_EXP), d));
      break;
    case R_AUTOSAVE:   QolSetAutoSave(!QolAutoSave()); break;
    case R_PANELS:     QolPanelsStep(d); break;
    case R_WIDE:       QolWidescreenSet(!QolWidescreenEnabled()); break;
    case R_SMOOTH:     snesrecomp_set_linear_filter(!snesrecomp_get_linear_filter()); break;
    default: break;
  }
}

static void Draw(void)
{
  char v[48];
  snes_ovl_fill_rect(s_px, W, H, 0, 0, W, H, 0xF00F1420u);
  snes_ovl_stroke_rect(s_px, W, H, 2, 2, W - 4, H - 4, 0xFF6B5630u);
  Text(24, 20, Tr("OPTIONS", "OPÇÕES"), 0xFFFFD24Du, 2);
  for (int i = 0; i < R_COUNT; i++) {
    const int y = ROW_Y + i * ROW_H, on = i == s_sel;
    if (on) {
      snes_ovl_fill_rect(s_px, W, H, 12, y, W - 24, ROW_H - 2, 0xFF27324Au);
      snes_ovl_fill_rect(s_px, W, H, 12, y, 3, ROW_H - 2, 0xFFFFD24Du);
    }
    Value(i, v, sizeof v);
    Text(24, y + 7, kRows[Pt()][i].label, on ? 0xFFFFFFFFu : 0xFFB8BDC8u, 2);
    /* Values that do not fit beside the label drop to the small size. */
    const int room = W - 24 - 24 - 16 * Length(kRows[Pt()][i].label) - 16;
    const int k = 16 * Length(v) <= room ? 2 : 1;
    Text(W - 24 - 8 * k * Length(v), y + (k == 2 ? 7 : 10), v, on ? 0xFFFFD24Du : 0xFF8FB8E8u, k);
  }
  const int hy = ROW_Y + R_COUNT * ROW_H + 10;
  Text(24, hy, s_confirm ? Tr("PRESS A AGAIN TO CONFIRM.", "APERTE A DE NOVO PARA CONFIRMAR.") : kRows[Pt()][s_sel].help1, 0xFFE2E5EBu, 1);
  Text(24, hy + 15, s_confirm ? "" : kRows[Pt()][s_sel].help2, 0xFFE2E5EBu, 1);
  const int by = H - 34;
  Text(24, by + 5, Tr("D-PAD SELECTS AND CHANGES", "DIRECIONAL ESCOLHE E MUDA"), 0xFF8A92A3u, 1);
  snes_ovl_draw_button(s_px, W, H, 300, by, 'A', SNES_OVL_COL_A);
  Text(324, by + 5, Tr("CHANGE", "MUDAR"), 0xFFE2E5EBu, 1);
  snes_ovl_draw_button(s_px, W, H, 392, by, 'B', SNES_OVL_COL_B);
  Text(416, by + 5, Tr("CLOSE", "FECHAR"), 0xFFE2E5EBu, 1);
}

/* ── state ──────────────────────────────────────────────────────────────── */

int QolMenuPollOpen(void)
{
  const uint32_t chord = (1u << kGamepadBtn_Back) | (1u << kGamepadBtn_Start);
  const int held = (snesrecomp_desktop_pad_held() & chord) == chord;
  const uint8_t *keys = g_window ? snesrecomp_sdl_get_keyboard_state() : NULL;
  const int key = keys && keys[SDL_SCANCODE_HOME];
  const int hit = (held && !s_chord_was) || (key && !s_key_was);
  s_chord_was = held;
  s_key_was = key;
  if (!hit) return 0;
  s_open = s_dirty = 1;
  s_confirm = 0;
  s_prev = ~0u;            /* what is held now is not a press */
  s_dir = 0;
  return 1;
}

static void Press(uint32_t b)
{
  s_dirty = 1;
  if (b & (SNES_PAD_UP | SNES_PAD_DOWN)) {
    s_confirm = 0;
    s_sel = (s_sel + ((b & SNES_PAD_UP) ? R_COUNT - 1 : 1)) % R_COUNT;
  } else if (b & (SNES_PAD_LEFT | SNES_PAD_RIGHT)) {
    Change(s_sel, (b & SNES_PAD_LEFT) ? -1 : 1);
  } else if (b & SNES_PAD_A) {
    if (s_sel != R_LOAD) { Change(s_sel, 1); return; }
    if (QolAutoSaveAge() < 0) return;
    if (!s_confirm) { s_confirm = 1; return; }
    s_confirm = 0;
    if (QolAutoSaveLoad()) s_open = 0;
    snes_osd_push(s_open ? Tr("Auto-save: error", "Auto-save: erro") : "Auto-save", 1500);
  } else if (b & (SNES_PAD_B | SNES_PAD_START)) {
    if (s_confirm) s_confirm = 0;
    else s_open = 0;
  }
}

void QolMenuNav(uint32_t in, uint32_t now)
{
  const uint32_t dirs = SNES_PAD_UP | SNES_PAD_DOWN;
  const uint32_t hit = in & ~s_prev;
  s_prev = in;
  if (hit) Press(hit & (0u - hit));
  const uint32_t d = in & dirs;
  if (!d || d == dirs || d != s_dir) { s_dir = d; s_since = s_last = now; return; }
  if (now - s_since >= SNES_OVL_REPEAT_DELAY && now - s_last >= SNES_OVL_REPEAT_RATE) {
    s_last = now;
    Press(d);
  }
}

int QolMenuImage(const uint32_t **pixels, int *w, int *h)
{
  if (!s_open) return 0;
  if (s_dirty) { Draw(); s_dirty = 0; }
  *pixels = s_px; *w = W; *h = H;
  return 1;
}

/* Final Fantasy VI — art beside the 4:3 picture. See qol_panels.h. */
#include "qol_panels.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SDL_MAIN_HANDLED 1
#include "desktop/sdl_compat.h"
#include "host_main.h"
#include "config.h"          /* kGamepadBtn_* */
#include "qol_ini.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#include "stb/stb_image.h"

static const char *const kPairs[] = {
  "edgar-celes", "cyan-shadow", "relm-terra", "off",
};
#define kPairCount ((int)(sizeof kPairs / sizeof kPairs[0]))

static char s_pair[128];
static int s_was_held;

/* Textures live and die with their renderer. */
static SDL_Renderer *s_owner;
static SDL_Texture *s_tex[2];
static int s_w[2], s_h[2];
static int s_loaded;

static void FreeTextures(void)
{
  for (int i = 0; i < 2; i++) {
    if (s_tex[i]) SDL_DestroyTexture(s_tex[i]);
    s_tex[i] = NULL;
  }
  s_loaded = 0;
}

static void LoadSide(int side, const char *name)
{
  char path[1200], *slash;
  /* A name, never a path. */
  if (!name[0] || strpbrk(name, "/\\:") || name[0] == '.') return;
  QolIniPath(path, 1024);
  slash = strrchr(path, '/');
#ifdef _WIN32
  char *back = strrchr(path, '\\');
  if (back > slash) slash = back;
#endif
  const size_t dir = slash ? (size_t)(slash - path) + 1 : 0;
  snprintf(path + dir, sizeof path - dir, "panels/%s.png", name);

  int w = 0, h = 0, n = 0;
  unsigned char *px = stbi_load(path, &w, &h, &n, 4);
  if (!px) {
    fprintf(stderr, "[qol] panels: cannot load %s (%s)\n", path, stbi_failure_reason());
    return;
  }
  SDL_Texture *t = SDL_CreateTexture(s_owner, SDL_PIXELFORMAT_ABGR8888,
                                     SDL_TEXTUREACCESS_STATIC, w, h);
  if (t) {
    SDL_UpdateTexture(t, NULL, px, w * 4);
    snesrecomp_sdl_set_texture_opaque(t);
    snesrecomp_sdl_set_texture_linear(t, 1);
  } else {
    fprintf(stderr, "[qol] panels: no texture for %s (%s)\n", path, SDL_GetError());
  }
  stbi_image_free(px);
  s_tex[side] = t;
  s_w[side] = w;
  s_h[side] = h;
}

static void LoadPair(void)
{
  s_loaded = 1;
  char names[sizeof s_pair];
  snprintf(names, sizeof names, "%s", s_pair);
  char *dash = strchr(names, '-');
  if (!dash) return;               /* off */
  *dash = '\0';
  LoadSide(0, names);
  LoadSide(1, dash + 1);
  fprintf(stderr, "[qol] panels=%s\n", s_pair);
}

void QolPanelsAfterConfig(void)
{
  if (!QolIniGet("Panels", s_pair, sizeof s_pair) || !s_pair[0])
    snprintf(s_pair, sizeof s_pair, "%s", kPairs[0]);
}

void QolPanelsStep(int d)
{
  int i = 0;
  while (i < kPairCount && strcmp(kPairs[i], s_pair)) i++;
  i = i >= kPairCount ? 0 : (i + d + kPairCount) % kPairCount;
  snprintf(s_pair, sizeof s_pair, "%s", kPairs[i]);
  QolIniSet("Panels", s_pair);
  FreeTextures();                  /* same thread as the presenter */
}

/* "EDGAR E CELES", "DESLIGADO" */
const char *QolPanelsLabel(const char *and_word)
{
  static char out[sizeof s_pair + 16];
  const char *dash = strchr(s_pair, '-');
  if (!dash) return NULL;
  snprintf(out, sizeof out, "%.*s %s %s", (int)(dash - s_pair), s_pair, and_word, dash + 1);
  for (char *c = out; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
  return out;
}

void QolPanelsBeforeFrame(void)
{
  const uint32_t chord = (1u << kGamepadBtn_Back) | (1u << kGamepadBtn_L1);
  const int held = (snesrecomp_desktop_pad_held() & chord) == chord;
  if (held && !s_was_held) QolPanelsStep(1);
  s_was_held = held;
}

/* Fill `band` with the art: whole height, centred, sides cropped to fit. */
static void DrawSide(int side, SDL_Rect band)
{
  if (!s_tex[side]) return;
  SDL_Rect src = {0, 0, s_w[side], s_h[side]};
  const long long want = (long long)s_h[side] * band.w;
  if (want < (long long)s_w[side] * band.h) {
    src.w = (int)(want / band.h);
    src.x = (s_w[side] - src.w) / 2;
  } else {
    src.h = (int)((long long)s_w[side] * band.h / band.w);
    src.y = (s_h[side] - src.h) / 2;
  }
  if (src.w < 1 || src.h < 1) return;
  snesrecomp_sdl_render_texture(s_owner, s_tex[side], &src, &band);
}

void QolPanelsDraw(void *renderer, int pic_x, int pic_w, int out_w, int out_h)
{
  if (renderer != (void *)s_owner || !renderer) {
    FreeTextures();
    s_owner = (SDL_Renderer *)renderer;
  }
  if (!renderer) return;
  const int right = out_w - pic_x - pic_w;
  /* A sliver of art beside a wide picture is noise. */
  if (out_h <= 0 || pic_x * 12 < out_w || right * 12 < out_w) return;
  if (!s_loaded) LoadPair();
  DrawSide(0, (SDL_Rect){0, 0, pic_x, out_h});
  DrawSide(1, (SDL_Rect){pic_x + pic_w, 0, right, out_h});
}

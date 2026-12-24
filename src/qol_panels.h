#ifndef QOL_PANELS_H
#define QOL_PANELS_H
/*
 * Final Fantasy VI — art beside the 4:3 picture, for the SDL presenter (the
 * only one on the Switch; qol_bezel.c serves the desktop OpenGL one).
 *
 * qol.ini [QoL]:
 *   Panels = edgar-celes      ; <left>-<right>, or off
 *
 * Each name is panels/<name>.png beside the program. "-" + L steps through the
 * built-in pairs and off, and saves the choice. The art is only drawn in the
 * space the picture leaves free: it never covers or resizes the game.
 */
void QolPanelsAfterConfig(void);
void QolPanelsBeforeFrame(void);
void QolPanelsStep(int direction);
const char *QolPanelsLabel(const char *and_word);
/* SnesDesktopHostGame.sdl_draw_borders. */
void QolPanelsDraw(void *renderer, int pic_x, int pic_w, int out_w, int out_h);
#endif

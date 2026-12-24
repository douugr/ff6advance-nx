#ifndef QOL_MENU_H
#define QOL_MENU_H
#include <stdint.h>
/* The in-game options panel: "-" and "+" together (Home on a keyboard). The
 * host freezes the game while it is open; see SnesDesktopHostGame.menu_*. */
int  QolMenuPollOpen(void);
void QolMenuNav(uint32_t inputs, uint32_t now_ms);
int  QolMenuImage(const uint32_t **pixels, int *w, int *h);
#endif

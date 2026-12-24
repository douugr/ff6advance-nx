#ifndef QOL_PLAY_H
#define QOL_PLAY_H
/*
 * Final Fantasy VI — play conveniences, all off the guest's own data. No ROM
 * file is touched; everything is a qol.ini [QoL] preference.
 *
 *   Dash         = on   ; hold Cancel to walk at the Sprint Shoes' speed
 *   FastForward  = 3    ; hold ZR (or the host's Turbo key); 0 = off, 2..4
 *   ExpRate / MagicRate / GilRate = 1   ; 1, 2, 4 or 8 times
 *   AutoSave     = on   ; saves/auto.sav on a map change and when leaving
 */
#include <stddef.h>

enum { QOL_EXP, QOL_MAGIC, QOL_GIL, QOL_RATES };

void QolPlayAfterConfig(void);
void QolPlayBeforeFrame(void);
void QolPlayAfterFrame(void);
void QolPlayShutdown(void);

int  QolDash(void);
void QolSetDash(int on);
int  QolFastForward(void);
void QolSetFastForward(int factor);
int  QolRate(int which);
void QolSetRate(int which, int times);
int  QolAutoSave(void);
void QolSetAutoSave(int on);
/* Minutes since the automatic save was written, or -1 when there is none. */
int  QolAutoSaveAge(void);
/* No loaded state replaces the game's own saves; see qol_play.c. */
int  QolAutoSaveLoad(void);

#endif
